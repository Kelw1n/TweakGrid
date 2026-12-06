    bool reportHasBaseline_ = false;
    Text profileName_, profileDescription_, reportTitle_, reportBody_;
    std::set<Text> favorites_ = favoriteIds();
    bool favoritesOnly_ = false;
    Snapshot previousState_;
    Text snapshotError_;
    struct RecoveryRow { Text label; std::optional<Tweak> tweak; std::optional<Batch> batch; bool nvidia=false; };
    std::vector<RecoveryRow> recoveryRows_;
    std::atomic<bool> cancelRequested_{false};
    std::atomic<size_t> workDone_{0}, workTotal_{0};
    std::mutex workMutex_;
    Text workStep_;
    bool canCancel_ = false;
    ULONGLONG operationStarted_ = 0;
    HWND progress_ = nullptr, cancelWork_ = nullptr;
    WorkProgress workProgress() {
        return [this](size_t done,size_t total,const Text& step) {
            workDone_=done; workTotal_=total;
            {std::lock_guard lock(workMutex_);workStep_=step;}
            return !cancelRequested_.load();
        };
    }
    void updateProgress() {
        const bool active=taskBusy_||setupRunning_;
        if(!active)return;
        Text step;{std::lock_guard lock(workMutex_);step=workStep_;}
        if(!activeSetup_.empty())step=setupTitle(activeSetup_);
        const auto done=workDone_.load(),total=workTotal_.load();
        SendMessageW(progress_,PBM_SETRANGE32,0,std::max<size_t>(1,total));
        SendMessageW(progress_,PBM_SETPOS,done,0);
        footer_=Text(tr(L"Working: "))+step+L" / "+(total?std::to_wstring(done)+L"/"+std::to_wstring(total):Text(tr(L"Checking")))+
            L" / "+std::to_wstring((GetTickCount64()-operationStarted_)/1000)+L" s";
        if(cancelRequested_)footer_+=tr(L" / stopping after current step");
        layout();
    }
    Snapshot captureCurrentState() { return runTask([&] { return captureState(working_, reports_); }); }
    void initializeSnapshot() {
        if(startup_.testUi)return;
        auto prior=loadState(snapshotError_);
        if(prior) {
            previousState_=std::move(*prior);
            Text error;
            if(!saveState(captureCurrentState(),error))snapshotError_=error;
        }
    }
    void showFeatureReport(const Text& title,const Text& body, bool baseline = false) {
        reportHasBaseline_=baseline;
        reportTitle_=title; reportBody_=body; setPage(Page::Report);setText(journal_,reportBody_);
    }
    void hardwareReport() { showFeatureReport(tr(L"PC REPORT"),runTask([]{return pcReport();})); }
    void stateReport() {
        refreshSettings(false);
        showFeatureReport(tr(L"STATE CHANGES"),snapshotError_+L"\r\n"+compareState(previousState_,captureCurrentState())+
            Text(tr(L"\r\nChanges may come from Windows, drivers, other apps or TweakGrid. This report does not assign a cause.")),true);
    }
    void saveBaseline() {
        refreshSettings(false);auto snapshot=captureCurrentState();Text error;
        if(!saveState(snapshot,error)){showError(error);return;}
        previousState_=std::move(snapshot);snapshotError_.clear();stateReport();
    }
    void toggleFavorite() {
        const auto row=settingsRow();if(row<0)return;
        auto next=favorites_;const auto& id=working_[row].id;
        if(next.contains(id))next.erase(id);else next.insert(id);
        if(!saveFavoriteIds(next)){showError(tr(L"Could not save favorites."));return;}
        favorites_=std::move(next);rebuildSettings();
    }
    void exportDiagnostic() {
        const auto path=fileDialog(window_,true,L"Text (*.txt)\0*.txt\0",L"txt");if(path.empty())return;
        refreshSettings(false);
        Text output=L"TweakGrid 0.12.2\r\n\r\n";
        output+=runTask([]{return pcReport();});
        output+=L"\r\nSTATUS / СОСТОЯНИЕ\r\n";
        for(size_t i=0;i<working_.size();++i)output+=working_[i].id+L" / "+statusText(reports_[i].state)+L"\r\n"+reports_[i].detail+L"\r\n";
        output+=L"\r\nSETUP\r\n";
        for(const auto& step:setup_)output+=step.id+L" / "+setupStatus(step.state)+L" / "+step.result+L"\r\n";
        output+=L"\r\nSESSION LOG\r\n"+journalText_+L"\r\nSNAPSHOT CHANGES\r\n"+compareState(previousState_,captureCurrentState());
        Text error;if(!writeTextFile(path,output,error))showError(error);else note(tr(L"Diagnostic report saved locally."));
    }
    void refreshRecovery() {
        recoveryRows_.clear();
        const auto tweaks=runTask([]{return configuredCatalog();});
        for(const auto& tweak:tweaks)if(hasRestorePoint(tweak))recoveryRows_.push_back({tweakLabel(tweak),tweak});
        DWORD error=0;
        for(const auto& device:devices(error)) {
            auto tweak=irqTweak(device,storedIrqMask(device).value_or(1));
            if(hasRestorePoint(tweak))recoveryRows_.push_back({L"IRQ / "+device.name,tweak});
        }
        for(const auto& batch:batchHistory())if(!batch.restored)recoveryRows_.push_back({Text(tr(L"Batch / "))+batchDate(batch),{},batch});
        const auto nv=runTask([]{return inspectNvidiaV4();});
        if(nv.hasUndo)recoveryRows_.push_back({L"NVIDIA V4",{},{},true});
        populating_=true;ListView_DeleteAllItems(historyList_);
        for(size_t i=0;i<recoveryRows_.size();++i){addRow(historyList_,static_cast<int>(i),recoveryRows_[i].label);cell(historyList_,static_cast<int>(i),1,tr(L"Saved"));}
        if(!recoveryRows_.empty())select(historyList_,0);populating_=false;previewRecovery();
    }
    void previewRecovery() {
        const auto i=selectedRow(historyList_);
        if(i<0||static_cast<size_t>(i)>=recoveryRows_.size()){
            setText(details_,tr(L"No TweakGrid restore points found. BYND-TOOL has its own backup and restore interface."));EnableWindow(historyRestore_,FALSE);return;
        }
        const auto row=recoveryRows_[i];Text out=row.label+L"\r\n\r\n";bool blocked=false;
        if(row.nvidia){const auto nv=runTask([]{return inspectNvidiaV4();});out+=nv.detail;blocked=!nv.readable||!nv.hasUndo;}
        else {
            const auto changes=runTask([&]{return row.batch?previewBatchUndo(*row.batch):previewRestore(*row.tweak);});
            blocked=changes.empty();
            for(const auto& change:changes){blocked|=change.error;out+=(change.error?Text(tr(L"CONFLICT / ")):Text{})+change.address+L"\r\n"+localizedText(change.current)+L" -> "+localizedText(change.target)+L"\r\n\r\n";}
        }

        historyPreviewStamp_=out;setText(details_,out);EnableWindow(historyRestore_,!blocked);
    }
    void restoreRecovery() {
        if(operationActive())return;
        auto i=selectedRow(historyList_);if(i<0||static_cast<size_t>(i)>=recoveryRows_.size())return;
        const auto row=recoveryRows_[i];const auto reviewed=historyPreviewStamp_;previewRecovery();
        if(reviewed!=historyPreviewStamp_||!IsWindowEnabled(historyRestore_)){note(tr(L"Values changed. Review the updated rollback preview."));return;}
        bool elevated=row.nvidia||(row.batch&&row.batch->elevated)||(row.tweak&&requiresAdmin(*row.tweak));
        if(elevated&&!admin_){auto error=runElevated(executable(),L"--recovery --user="+userSid()+(russian()?L" --lang=ru":L" --lang=en"));if(error)showError(windowsError(error));else DestroyWindow(window_);return;}
        if(MessageBoxW(window_,(Text(tr(L"Restore the saved value(s)?\r\n\r\n"))+row.label).c_str(),brand::title,MB_OKCANCEL|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDOK)return;
        Text error;
        if(row.nvidia)error=runTask([]{return changeNvidiaV4(true);});
        else if(row.batch){const auto results=runTask([&]{return undoBatch(row.batch->label,error,true);});for(const auto& outcome:results)note(outcome.message);}
        else {const auto outcome=runTask([&]{return restore(*row.tweak);});note(outcome.message);if(!outcome.message.starts_with(L"Restored"))error=outcome.message;}
        if(!error.empty())showError(error);refreshSettings(false);refreshRecovery();
    }
