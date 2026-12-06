    static constexpr wchar_t nvidiaDriverStep[] = L"driver:nvidia";
    static constexpr wchar_t nvidiaPresetStep[] = L"preset:nvidia-v4";

    bool acquireSetupLock() {
        if (setupLock_) return true;
        const auto mutex = CreateMutexW(nullptr, FALSE, (L"Local\\TweakGrid-Setup-" + userSid()).c_str());
        if (!mutex) return false;
        const auto status = WaitForSingleObject(mutex, 0);
        if (status != WAIT_OBJECT_0 && status != WAIT_ABANDONED) { CloseHandle(mutex); return false; }
        setupLock_ = mutex;
        return true;
    }
    void releaseSetupLock() {
        if (!setupLock_) return;
        ReleaseMutex(setupLock_);
        CloseHandle(std::exchange(setupLock_, nullptr));
    }
    bool persistSetup() {
        if (setup_ == setupStored_) return true;
        const bool temporary = !setupLock_;
        if (!acquireSetupLock()) {
            setup_ = setupStored_;
            showError(tr(L"The setup queue is open in another running instance."));
            return false;
        }
        const auto stored = loadSetupQueue();
        DWORD error = ERROR_SUCCESS;
        if (stored && *stored == setupStored_) error = saveSetupQueue(setup_);
        else error = ERROR_RETRY;
        const auto current = loadSetupQueue();
        if (temporary) releaseSetupLock();
        if (current) setupStored_ = *current;
        if (!error) return true;
        if (current) setup_ = *current;
        showError(error == ERROR_RETRY ? tr(L"The queue changed in another window. The latest version was loaded.") : windowsError(error));
        return false;
    }
    std::optional<size_t> setupApp(const Text& id) const {
        if (!id.starts_with(L"app:")) return {};
        const auto apps = packApps();
        for (size_t i = 0; i < apps.size(); ++i)
            if (id.substr(4) == apps[i].installId) return i;
        return {};
    }
    Text setupTitle(const Text& id) const {
        if (id == nvidiaDriverStep) return tr(L"NVIDIA driver setup");
        if (id == nvidiaPresetStep) return L"NVIDIA LLC-OPTIMIZED-V4";
        if (const auto index = setupApp(id)) {
            const auto& app = packApps()[*index];
            return russian() ? app.russian : app.english;
        }
        const auto item = std::ranges::find(working_, id, &Tweak::id);
        return item == working_.end() ? id : tweakLabel(*item);
    }
    const wchar_t* setupStatus(SetupState state) const {
        switch (state) {
        case SetupState::Ready: return tr(L"Queued");
        case SetupState::Running: return tr(L"Running");
        case SetupState::Done: return tr(L"Verified");
        case SetupState::Pending: return tr(L"Pending");
        case SetupState::Failed: return tr(L"Needs attention");
        }
        return L"";
    }
    void renderSetupDetail() {
        if (page_ != Page::Setup) return;
        const auto row = selectedRow(setupList_);
        const auto valid = row >= 0 && static_cast<size_t>(row) < setupRows_.size();
        Text out;
        if (!setupReadable_) out = tr(L"Could not read the saved setup queue.");
        else if (setupRows_.empty()) out = tr(L"Queue empty. Add tweaks from TWEAKS or add applications and NVIDIA steps from PACK.");
        else if (valid) {
            const auto& id = setupRows_[row];
            out = setupTitle(id) + L"\r\n";
            if (id == nvidiaDriverStep) out += tr(L"Opens the bundled NVIDIA driver installer if Windows has no active NVIDIA display driver.") + Text(L"\r\n");
            if (id == nvidiaPresetStep) out += tr(L"Changes the NVIDIA Base Profile for the whole driver.") + Text(L"\r\n");
            const auto step = std::ranges::find(setup_, id, &SetupStep::id);
            if (step != setup_.end()) {
                out += Text(setupStatus(step->state)) + L"\r\n\r\n" + localizedText(step->result);
                if (!step->device.empty()) out += L"\r\n" + step->device;
                if (!step->edits.empty()) out += L"\r\n" + Text(tr(L"Custom values queued."));
            }
        }
        setText(details_, out);
    }
    std::vector<Text> orderedSetupRows() const {
        std::vector<Text> rows;
        rows.reserve(setup_.size());
        for (const auto& step : setup_) rows.push_back(step.id);
        const auto priority = [](const Text& id) {
            if (id == nvidiaDriverStep) return 0;
            if (id.starts_with(L"app:")) return 1;
            return id == nvidiaPresetStep ? 3 : 2;
        };
        std::stable_sort(rows.begin(), rows.end(), [&](const Text& a, const Text& b) { return priority(a) < priority(b); });
        return rows;
    }
    void renderSetup(bool rebuild = false) {
        if (page_ != Page::Setup) return;
        const auto prior = selectedRow(setupList_);
        auto rows = orderedSetupRows();
        populating_ = true;
        if (rebuild || rows != setupRows_) {
            const Text selected = prior >= 0 && static_cast<size_t>(prior) < setupRows_.size() ? setupRows_[prior] : Text{};
            setupRows_ = std::move(rows);
            ListView_DeleteAllItems(setupList_);
            for (size_t i = 0; i < setupRows_.size(); ++i) addRow(setupList_, static_cast<int>(i), setupTitle(setupRows_[i]));
            const auto match = std::ranges::find(setupRows_, selected);
            if (match != setupRows_.end()) select(setupList_, static_cast<int>(match - setupRows_.begin()));
            else if (!setupRows_.empty()) select(setupList_, std::clamp(prior, 0, static_cast<int>(setupRows_.size() - 1)));
        }
        for (size_t i = 0; i < setupRows_.size(); ++i) {
            const auto step = std::ranges::find(setup_, setupRows_[i], &SetupStep::id);
            cell(setupList_, static_cast<int>(i), 1, step == setup_.end() ? L"" : setupStatus(step->state));
        }
        populating_ = false;
        EnableWindow(setupList_, setupReadable_);
        EnableWindow(setupRun_, !setupRunning_ && setupReadable_ && !setup_.empty());
        renderSetupDetail();
    }
    SetupStep capturedSetupStep(const Text& id) const {
        SetupStep step{id};
        const auto row = std::ranges::find(working_, id, &Tweak::id);
        if (row == working_.end()) return step;
        step.device = row->deviceId;
        const auto index = static_cast<size_t>(row - working_.begin());
        for (auto it = edits_.lower_bound({index, 0}); it != edits_.end() && it->first.first == index; ++it)
            step.edits += std::to_wstring(it->first.second) + L":" + it->second + L";";
        return step;
    }
    void removeSelectedSetupStep() {
        const auto index = selectedRow(setupList_);
        if (setupRunning_ || !setupReadable_ || index < 0 || static_cast<size_t>(index) >= setupRows_.size()) return;
        const auto id = setupRows_[index];
        std::erase_if(setup_, [&](const SetupStep& step) { return step.id == id; });
        persistSetup();
        renderSetup();
    }
    void addSetupSteps(std::vector<SetupStep> steps) {
        if (setupRunning_) return;
        if (!reloadSetup()) { showError(tr(L"Could not read the saved setup queue.")); return; }
        size_t changed = 0;
        for (auto& step : steps) {
            const auto prior = std::ranges::find(setup_, step.id, &SetupStep::id);
            if (prior == setup_.end()) {
                setup_.push_back(std::move(step));
                ++changed;
            } else if (prior->device != step.device || prior->edits != step.edits) {
                *prior = std::move(step);
                ++changed;
            }
        }
        if (persistSetup())
            note(changed ? Text(tr(L"Steps added or updated in SETUP: ")) + std::to_wstring(changed) :
                           Text(tr(L"Already in SETUP.")));
        renderSetup();
    }
    void addCheckedSetupTweaks() {
        std::vector<SetupStep> steps;
        for (auto row : checked()) steps.push_back(capturedSetupStep(working_[row].id));
        if (!steps.empty()) addSetupSteps(std::move(steps));
    }
    bool nvidiaSetupMatches(const NvidiaV4Report& report) const {
        return report.readable && report.matched && report.matched + report.unsupported == report.total;
    }
    void verifySetupQueue() {
        if (!setupReadable_ || setupRunning_) return;
        if (!acquireSetupLock()) { renderSetup(); return; }
        std::optional<DWORD> inventory;
        if (std::ranges::any_of(setup_, [&](const SetupStep& step) { return setupApp(step.id).has_value(); }))
            inventory = readPackApps();
        for (auto& step : setup_) {
            const bool wasPending = step.state == SetupState::Pending;
            Restart restart = Restart::Boot;
            std::optional<Tweak> tweak;
            const auto app = setupApp(step.id);
            if (!app && step.id != nvidiaDriverStep && step.id != nvidiaPresetStep) {
                tweak = setupTweak(step);
                if (tweak) restart = tweak->restart;
            }
            if (step.state == SetupState::Pending && !step.session.empty() && currentSession(restart) == step.session) continue;
            bool matches = false;
            bool readable = true;
            if (app) {
                readable = inventory.has_value();
                matches = inventory && (*inventory & (1u << *app));
            } else if (step.id == nvidiaDriverStep) matches = !driverDevices(Binding::Nvidia).empty();
            else if (step.id == nvidiaPresetStep) {
                const auto result = inspectNvidiaV4();
                matches = nvidiaSetupMatches(result);
                readable = result.readable;
            } else {
                readable = tweak.has_value();
                if (tweak) {
                    const auto report = inspect(*tweak);
                    if (!wasPending && (report.state == State::Pending || report.state == State::SessionDiffers)) {
                        step.state = SetupState::Pending;
                        step.session = currentSession(restart);
                        step.result = restartText(restart);
                        continue;
                    }
                    matches = report.state == State::Match;
                }
            }
            if (!readable && step.state != SetupState::Running && step.state != SetupState::Pending) continue;
            if (matches) {
                step.state = SetupState::Done;
                step.session.clear();
                step.result = L"Verified on this PC.";
            } else if (step.state == SetupState::Done || step.state == SetupState::Pending || step.state == SetupState::Running) {
                step.result = step.state == SetupState::Running ?
                    L"Interrupted. Check the installer before retrying." : L"The expected state could not be verified.";
                step.state = SetupState::Failed;
                step.session.clear();
            }
        }
        persistSetup();
        releaseSetupLock();
        renderSetup();
    }
    bool reloadSetup() {
        const auto stored = loadSetupQueue();
        setupReadable_ = stored.has_value();
        setup_ = stored.value_or(std::vector<SetupStep>{});
        setupStored_ = setup_;
        return setupReadable_;
    }
    void openSetupQueue() {
        if (!setupRunning_) reloadSetup();
        renderSetup(true);
        if (!setupRunning_) verifySetupQueue();
    }
    void endSetup(const Text& message) {
        setupRunning_ = false;
        activeSetup_.clear();
        releaseSetupLock();
        KillTimer(window_, setupTimer);
        note(message);
        renderSetup(); layout();
    }
    void nextSetup() { PostMessageW(window_, WM_APP + 10, 0, 0); }
    bool saveSetupStep(SetupStep& step, SetupState state, const Text& result, const Text& session = {}) {
        step.state = state;
        step.result = result;
        step.session = session;
        if (!persistSetup()) { endSetup(tr(L"Queue paused because its progress could not be saved.")); return false; }
        renderSetup();
        return true;
    }
    void runSetupQueue() {
        if (setupRunning_ || !setupReadable_ || setup_.empty() || installer_ || nvidiaWorker_) return;
        verifySetupQueue();
        if (!acquireSetupLock()) { showError(tr(L"The setup queue is open in another running instance.")); return; }
        const auto stored = loadSetupQueue();
        if (!stored || *stored != setupStored_) {
            releaseSetupLock();
            openSetupQueue();
            note(tr(L"The queue changed. Review it before resuming."));
            return;
        }
        std::vector<Tweak> tweakSteps;
        bool elevate = false;
        for (const auto& step : setup_) {
            if (step.state == SetupState::Done || step.state == SetupState::Pending) continue;
            if(!advancedMode_&&(step.id==nvidiaPresetStep||step.id==nvidiaDriverStep)){
                releaseSetupLock();showError(tr(L"Enable advanced mode to apply these settings."));return;
            }
            if (step.id == nvidiaPresetStep || step.id == nvidiaDriverStep) elevate = true;
            if (const auto tweak = setupTweak(step)) {
                if(!advancedMode_&&advancedTweak(*tweak)){releaseSetupLock();showError(tr(L"Enable advanced mode to apply these settings."));return;}
                for (const auto& other : tweakSteps)
                    if (hasConflict(*tweak, other)) {
                        releaseSetupLock();
                        showError(tweakLabel(*tweak) + L" / " + tweakLabel(other) + L"\r\n" + conflictDetails(*tweak, other));
                        return;
                    }
                elevate |= requiresAdmin(*tweak);
                tweakSteps.push_back(*tweak);
            }
        }
        if (elevate && !admin_) {
            releaseSetupLock();
            const Text args = L"--setup-run --user=" + userSid() + (russian() ? L" --lang=ru" : L" --lang=en");
            const auto error = runElevated(executable(), args);
            if (error) showError(windowsError(error));
            else DestroyWindow(window_);
            return;
        }
        setupRunning_ = true;
        cancelRequested_ = false; operationStarted_ = GetTickCount64();
        renderSetup(); layout();
        nextSetup();
    }
    void advanceSetup() {
        if (!setupRunning_ || setupProcess_ || queueBusy_) return;
        if (cancelRequested_) { endSetup(tr(L"Stopped between steps. Remaining steps are kept in SETUP.")); return; }
        if (std::ranges::any_of(setup_, [](const SetupStep& step) { return step.state == SetupState::Pending; })) {
            endSetup(tr(L"Queue paused. Restart or sign out, then open SETUP to verify."));
            return;
        }
        std::vector<Tweak> tweaks;
        std::vector<size_t> positions;
        for (const auto& id : orderedSetupRows()) {
            const auto item = std::ranges::find(setup_, id, &SetupStep::id);
            if (item == setup_.end() || item->state == SetupState::Done || item->state == SetupState::Pending) continue;
            auto& step = *item;
            if (id == nvidiaDriverStep || setupApp(id)) {
                if (!saveSetupStep(step, SetupState::Running, L"Launching installer.")) return;
                activeSetup_ = id;
                DWORD error = 0;
                if (const auto app = setupApp(id)) error = startPackAppInstall(*app, setupProcess_);
                else {
                    const auto tools = packTools();
                    const auto selected = std::ranges::find_if(tools, [](const PackTool& tool) {
                        return Text(tool.path).ends_with(L"/NVCleanstall_1.19.0.exe");
                    });
                    if (selected == tools.end()) error = ERROR_FILE_NOT_FOUND;
                    else {
                        SHELLEXECUTEINFOW request{sizeof(request)};
                        request.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
                        request.hwnd = window_;
                        const auto image = executable();
                        const auto args = L"--pack-tool=" + std::to_wstring(selected - tools.begin());
                        request.lpFile = image.c_str();
                        request.lpParameters = args.c_str();
                        request.nShow = SW_SHOWNORMAL;
                        if (!ShellExecuteExW(&request)) error = GetLastError();
                        else setupProcess_ = request.hProcess;
                    }
                }
                if (error || !setupProcess_) {
                    if (saveSetupStep(step, SetupState::Failed, windowsError(error ? error : ERROR_GEN_FAILURE)))
                        endSetup(tr(L"Queue paused at an installer error."));
                } else SetTimer(window_, setupTimer, 300, nullptr);
                return;
            }
            if (id == nvidiaPresetStep) {
                if (!tweaks.empty()) break;
                const auto check = inspectNvidiaV4();
                if (nvidiaSetupMatches(check)) {
                    if (saveSetupStep(step, SetupState::Done, L"Verified on this PC.")) nextSetup();
                    return;
                }
                if (!check.canApply) {
                    if (saveSetupStep(step, SetupState::Failed, L"NVIDIA V4 is unavailable. Check PACK for details."))
                        endSetup(tr(L"Queue paused at NVIDIA V4."));
                    return;
                }
                if (!saveSetupStep(step, SetupState::Running, L"Applying NVIDIA V4.")) return;
                const auto error = runTask([&] { return changeNvidiaV4(false); });
                if (!error.empty() || !nvidiaSetupMatches(inspectNvidiaV4())) {
                    if (saveSetupStep(step, SetupState::Failed, error.empty() ? L"V4 verification failed." : error))
                        endSetup(tr(L"Queue paused at NVIDIA V4."));
                } else if (saveSetupStep(step, SetupState::Done, L"Supported V4 settings verified.")) nextSetup();
                return;
            }
            if (auto tweak = setupTweak(step)) {
                const auto state = inspect(*tweak).state;
                if (state != State::Unavailable && state != State::Error) {
                    step.device = tweak->deviceId;
                    positions.push_back(static_cast<size_t>(item - setup_.begin()));
                    tweaks.push_back(std::move(*tweak));
                    continue;
                }
            }
            if (saveSetupStep(step, SetupState::Failed, L"Required device or Windows component unavailable."))
                endSetup(tr(L"Queue paused at an unavailable tweak."));
            return;
        }
        if (tweaks.empty()) {
            endSetup(std::ranges::any_of(setup_, [](const SetupStep& step) { return step.state == SetupState::Pending; }) ?
                tr(L"Queue paused. Restart or sign out, then open SETUP to verify.") : tr(L"Setup queue complete."));
            return;
        }
        for (const auto index : positions) {
            setup_[index].state = SetupState::Running;
            setup_[index].result = L"Applying tweaks.";
        }
        if (!persistSetup()) { endSetup(tr(L"Queue paused because its progress could not be saved.")); return; }
        renderSetup();
        Text error;
        queueBusy_ = true;
        const auto outcomes = runTask([&] { return applyBatch(tweaks, error, workProgress()); }, true);
        queueBusy_ = false;
        bool failed = !error.empty();
        for (size_t i = 0; i < positions.size(); ++i) {
            auto& step = setup_[positions[i]];
            if (i >= outcomes.size()) {
                step.state = cancelRequested_ ? SetupState::Ready : SetupState::Failed;
                step.result = cancelRequested_ ? L"Not run: stopped between steps." : error.empty() ? L"Could not apply the tweak." : error;
                failed = true;
                continue;
            }
            const auto& result = outcomes[i];
            step.result = result.message;
            if ((result.message.starts_with(L"Applied") || result.message.starts_with(L"Already")) &&
                (result.report.state == State::Pending || result.report.state == State::SessionDiffers)) {
                step.state = SetupState::Pending;
                step.session = currentSession(tweaks[i].restart);
            } else if (result.report.state == State::Match &&
                       (result.message.starts_with(L"Applied") || result.message.starts_with(L"Already")))
                step.state = SetupState::Done;
            else {
                step.state = SetupState::Failed;
                failed = true;
            }
        }
        if (!persistSetup()) { endSetup(tr(L"Queue paused because its progress could not be saved.")); return; }
        refreshSettings(false);
        renderSetup();
        if (cancelRequested_) endSetup(tr(L"Stopped between steps. Remaining steps are kept in SETUP."));
        else if (failed) endSetup(tr(L"Queue paused. Review the failed steps."));
        else nextSetup();
    }
    void checkSetupProcess() {
        if (!setupProcess_ || WaitForSingleObject(setupProcess_, 0) != WAIT_OBJECT_0) return;
        DWORD code = ERROR_GEN_FAILURE;
        GetExitCodeProcess(setupProcess_, &code);
        CloseHandle(std::exchange(setupProcess_, nullptr));
        KillTimer(window_, setupTimer);
        const auto completedSetup = std::exchange(activeSetup_, Text{});
        const auto step = std::ranges::find(setup_, completedSetup, &SetupStep::id);
        if (step == setup_.end()) { endSetup(tr(L"The queue changed. Review it before resuming.")); return; }
        if (code && code != ERROR_SUCCESS_REBOOT_REQUIRED && code != ERROR_SUCCESS_REBOOT_INITIATED) {
            if (saveSetupStep(*step, SetupState::Failed, windowsError(code)))
                endSetup(tr(L"Queue paused at an installer error."));
            return;
        }
        if (const auto app = setupApp(step->id)) {
            const auto inventory = readPackApps();
            if (inventory && (*inventory & (1u << *app))) {
                if (saveSetupStep(*step, SetupState::Done, L"Installation verified.")) nextSetup();
                return;
            }
        } else if (!driverDevices(Binding::Nvidia).empty()) {
            if (saveSetupStep(*step, SetupState::Done, L"NVIDIA display driver detected.")) nextSetup();
            return;
        } else if (code == ERROR_SUCCESS_REBOOT_REQUIRED || code == ERROR_SUCCESS_REBOOT_INITIATED) {
            if (saveSetupStep(*step, SetupState::Pending, L"Restart Windows to verify the NVIDIA driver.", currentSession(Restart::Boot)))
                endSetup(tr(L"Queue paused. Restart or sign out, then open SETUP to verify."));
            return;
        }
        if (saveSetupStep(*step, SetupState::Failed, code ? windowsError(code) : L"Installation could not be verified."))
            endSetup(tr(L"Queue paused at an installer error."));
    }

    void refreshHistory() {
        Text selected = startup_.history;
        const auto row = selectedRow(historyList_);
        if (row >= 0 && static_cast<size_t>(row) < history_.size()) selected = history_[row].label;
        history_ = batchHistory();
        populating_ = true;
        ListView_DeleteAllItems(historyList_);
        int preferred = 0;
        for (size_t i = 0; i < history_.size(); ++i) {
            addRow(historyList_, static_cast<int>(i), batchDate(history_[i]));
            cell(historyList_, static_cast<int>(i), 1, history_[i].restored ? Text(tr(L"Restored")) :
                 std::to_wstring(history_[i].rows.size()) + tr(L" saved rows"));
            if (history_[i].label == selected) preferred = static_cast<int>(i);
        }
        if (!history_.empty()) select(historyList_, preferred);
        populating_ = false;
        previewHistory();
    }
    void previewHistory() {
        const auto row = selectedRow(historyList_);
        if (row < 0 || static_cast<size_t>(row) >= history_.size()) {
            setText(details_, tr(L"No saved tweak batches on this PC."));
            EnableWindow(historyRestore_, FALSE);
            historyPreviewStamp_.clear();
            return;
        }
        const auto& batch = history_[row];
        Text detail = batchDate(batch) + L"\r\n\r\n";
        if (batch.restored) detail += tr(L"Restored");
        const auto changes = previewBatchUndo(batch);
        bool blocked = false;
        for (const auto& change : changes) {
            blocked |= change.error;
            detail += (change.error ? Text(tr(L"CONFLICT / ")) : Text{}) + change.address + L"\r\n";
            detail += localizedText(change.current) + L" -> " + localizedText(change.target) + L"\r\n\r\n";
        }
        historyPreviewStamp_ = detail;
        setText(details_, (blocked ? Text(tr(L"Resolve marked conflicts before restoring.\r\n\r\n")) : Text{}) + detail);
        EnableWindow(historyRestore_, !blocked && !changes.empty());
    }
    void restoreHistoryEntry() {
        const auto row = selectedRow(historyList_);
        if (row < 0 || static_cast<size_t>(row) >= history_.size()) return;
        const auto reviewed = historyPreviewStamp_;
        const auto batch = history_[row];
        previewHistory();
        if (reviewed != historyPreviewStamp_ || !IsWindowEnabled(historyRestore_)) {
            note(tr(L"Values changed. Review the updated rollback preview."));
            return;
        }
        if (batch.elevated && !admin_) {
            const auto args = L"--history=" + batch.label + L" --user=" + userSid() + (russian() ? L" --lang=ru" : L" --lang=en");
            if (const auto error = runElevated(executable(), args)) showError(windowsError(error));
            else DestroyWindow(window_);
            return;
        }
        if (MessageBoxW(window_, (Text(tr(L"Restore this batch?")) + L"\r\n" + batchDate(batch)).c_str(),
                        brand::title, MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDOK) return;
        Text error;
        const auto outcomes = runTask([&] { return undoBatch(batch.label, error, true); });
        for (const auto& result : outcomes) note(result.message);
        if (!error.empty()) showError(error);
        refreshSettings(true);
        refreshHistory();
    }
