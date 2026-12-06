    HWND hardwareNav_=nullptr,recoveryNav_=nullptr,systemNav_=nullptr;
    HWND advancedButton_=nullptr,technicalButton_=nullptr,editorButton_=nullptr;
    HWND loadProfileButton_=nullptr,saveProfileButton_=nullptr,favoriteFilterButton_=nullptr,undoCardButton_=nullptr;
    HWND languageButtons_[2]{},systemButtons_[6]{},packRefreshButton_=nullptr,appStoreButton_=nullptr,appRemoveButton_=nullptr;
    HWND baselineButton_=nullptr,eyeMotionButton_=nullptr,eyeVisibleButton_=nullptr;
    bool advancedMode_=eyePreference(L"AdvancedMode").value_or(false);
    bool technicalDetails_=false;
    bool eyeAnimation_=eyePreference(L"LogoAnimation").value_or(false);
    int lastNavigationId_=0;
    int activeNavigationId() const {
        switch(page_){
        case Page::Settings:case Page::Preview:return SettingsTab;
        case Page::Hardware:case Page::Irq:return HardwareNav;
        case Page::Pack:return packMode_==PackMode::Apps?PackTab:HardwareNav;
        case Page::Setup:return SetupTab;
        case Page::Recovery:return RecoveryTab;
        case Page::System:case Page::Report:case Page::Journal:case Page::History:return SystemNav;
        }
        return 0;
    }
    int sidebarWidth() const { return px(208); }
    int contentLeft() const { return sidebarWidth()+px(24); }
    bool advancedTweak(const Tweak& t) const {
        if(t.binding==Binding::Nvidia || t.binding==Binding::Ethernet || t.id==L"raw-mouse" ||
           t.id==L"mmcss-off" || t.id==L"pack-disk-index-feature" || t.id==L"pack-usb-power" ||
           t.id.starts_with(L"pack-task-") || t.id.starts_with(L"pack-service-") ||
           t.id.starts_with(L"priority-") || t.id==L"interrupt-steering" ||
           t.id==L"timer-serialization" || impactLabel(t)==(russian()?L"Экспериментальный":L"Experimental"))return true;
        return false;
    }
    void toggleAdvancedMode() {
        if(operationActive())return;
        const DWORD enabled=advancedMode_?0:1;
        const auto error=RegSetKeyValueW(HKEY_CURRENT_USER,eyePreferences,L"AdvancedMode",REG_DWORD,&enabled,sizeof(enabled));
        if(error){showError(windowsError(error));return;}
        advancedMode_=enabled!=0;
        if(!advancedMode_){editing_=false;for(size_t i=0;i<working_.size();++i)if(advancedTweak(working_[i]))marked_[i]=false;
            if(page_==Page::Irq || (page_==Page::Pack&&packMode_==PackMode::Nvidia))openHardware();}
        rebuildSettings();layout();
    }
    void openHardware() {
        packMode_=PackMode::Tools;setPage(Page::Hardware);
    }
    void openSystem() {
        setPage(Page::System);
        setText(journal_,L"");
    }
    void setTechnicalDetails(bool visible) {
        technicalDetails_=visible;
        if(!visible)editing_=false;
        layout();updateDetail();
    }
    void createDesignControls() {
        inventoryButton_=button(L"Pack contents",PackInventory);
        clearFiltersButton_=button(L"Clear filters",ResetFilters);
        irqNavButton_=button(L"IRQ affinity",IrqTab);
        queueVerify_=button(L"Verify queue",SetupVerify);queueRemove_=button(L"Remove step",SetupRemoveStep);queueClear_=button(L"Clear finished",SetupRemove);
        windowsTools_=button(L"Windows tools",WindowsTools);
        addV4_=button(L"Queue V4",SetupAddV4);addDriver_=button(L"Queue driver",SetupAddDriver);
        hardwareNav_=button(L"Hardware",HardwareNav);
        recoveryNav_=button(L"Recovery",RecoveryTab);
        systemNav_=button(L"System",SystemNav);
        advancedButton_=button(L"Advanced mode",AdvancedMode);
        technicalButton_=button(L"Details",TechnicalDetails);
        editorButton_=button(L"Edit values",EditValues);
        loadProfileButton_=button(L"Load profile",LoadProfile);
        saveProfileButton_=button(L"Save profile",SaveProfile);
        favoriteFilterButton_=button(L"Favorites",FavoriteFilter);
        undoCardButton_=button(L"Undo tweak",Undo);
        packRefreshButton_=button(L"Refresh",PackRefresh);
        appStoreButton_=button(L"Store",PackAppStore);
        appRemoveButton_=button(L"Remove app",PackAppRemove);
        languageButtons_[0]=button(L"EN",LanguageEnglish);
        languageButtons_[1]=button(L"RU",LanguageRussian);
        const int ids[]={PcReport,StateChanges,ExportDiagnostic,JournalTab,HistoryTab,SaveBaseline};
        const wchar_t* labels[]={L"PC report",L"State changes",L"Export diagnostics",L"Operation log",L"History",L"Save baseline"};
        for(size_t i=0;i<6;++i)systemButtons_[i]=button(labels[i],ids[i]);
        baselineButton_=button(L"Save baseline",SaveBaseline);
        eyeMotionButton_=button(L"Animate logo",ToggleEyeMotion);
        eyeVisibleButton_=button(L"Show logo",ToggleEye);
    }
    int contentTop() const {
        if(page_==Page::Settings)return px(filtersShown_?272:188);
        if(page_==Page::Preview||(page_==Page::Pack&&packMode_==PackMode::Nvidia))return px(188);
        if(page_==Page::System)return px(244);
        if(page_==Page::Hardware || page_==Page::System)return px(192);
        return px(142);
    }
    void layout() {
        if(!window_||!launch_)return;
        RECT area{};GetClientRect(window_,&area);
        const int w=area.right,h=area.bottom,m=contentLeft(),end=w-px(24),cw=std::max(px(600),end-m),gap=px(16);
        const bool settingsPage=page_==Page::Settings,devicePage=page_==Page::Irq;
        const bool previewPage=page_==Page::Preview,setupPage=page_==Page::Setup;
        const bool historyPage=page_==Page::History||page_==Page::Recovery;
        const bool hardwarePage=page_==Page::Hardware,systemPage=page_==Page::System;
        const bool appsPage=page_==Page::Pack&&packMode_==PackMode::Apps;
        const bool nvidiaPage=page_==Page::Pack&&packMode_==PackMode::Nvidia;
        const bool fullPage=page_==Page::Journal||page_==Page::Report||previewPage||hardwarePage||systemPage||appsPage||nvidiaPage;
        HWND navs[]={tabs_[0],hardwareNav_,tabs_[1],tabs_[2],recoveryNav_,systemNav_};
        for(size_t i=0;i<6;++i)place(navs[i],px(14),px(132+static_cast<int>(i)*49),sidebarWidth()-px(28),px(42));
        const auto active=activeNavigationId();
        if(lastNavigationId_!=active){
            lastNavigationId_=active;
            // Same-position MoveWindow does not reliably repaint owner-drawn siblings.
            // The parent uses WS_CLIPCHILDREN, so invalidating it is insufficient.
            for(auto nav:navs)if(nav)InvalidateRect(nav,nullptr,FALSE);
        }
        place(authorLink_,px(20),h-px(36),sidebarWidth()-px(40),px(22));
        place(advancedButton_,px(14),h-px(154),sidebarWidth()-px(28),px(39));
        setText(advancedButton_,advancedMode_?tr(L"Advanced: on"):tr(L"Advanced: off"));
        setText(eyeMotionButton_,eyeAnimation_?tr(L"Pause logo"):tr(L"Animate logo"));
        setText(eyeVisibleButton_,eyeVisible_?tr(L"Hide logo"):tr(L"Show logo"));
        place(languageButtons_[0],px(14),h-px(101),px(82),px(32));
        place(languageButtons_[1],px(104),h-px(101),px(82),px(32));
        place(more_,0,0,0,0,false);place(options_,0,0,0,0,false);
        setText(apply_,previewPage?tr(L"Apply selected"):tr(L"Review changes"));
        place(apply_,m,px(88),px(154),px(36),settingsPage||previewPage);
        place(setupCapture_,m+px(164),px(88),px(154),px(36),settingsPage);
        const int searchWidth=std::clamp(cw-px(574),px(120),px(600));
        place(search_,m+px(330),px(91),searchWidth,px(30),settingsPage);
        place(filters_,m+px(342)+searchWidth,px(88),px(100),px(36),settingsPage);
        place(favoriteFilterButton_,m+px(454)+searchWidth,px(88),px(120),px(36),settingsPage);
        setText(favoriteFilterButton_,favoritesOnly_?tr(L"All"):tr(L"Favorites"));
        place(loadProfileButton_,m,px(136),px(126),px(32),settingsPage||previewPage);
        place(saveProfileButton_,m+px(136),px(136),px(126),px(32),settingsPage||previewPage);
        place(refresh_,m+px(272),px(136),px(100),px(32),settingsPage);
        EnableWindow(saveProfileButton_,!checked().empty());
        const bool filters=settingsPage&&filtersShown_;
        place(clearFiltersButton_,m+px(515),px(182),px(130),px(30),filters);
        place(stateFilter_,m,px(182),px(155),px(250),filters);
        place(hardwareFilter_,m+px(165),px(182),px(155),px(250),filters);
        place(restartFilter_,m+px(330),px(182),px(175),px(250),filters);
        place(driverLabels_[0],m,px(226),px(80),px(26),filters&&advancedMode_);
        place(driverCombo_[0],m+px(85),px(226),px(250),px(250),filters&&advancedMode_);
        place(driverLabels_[1],m+px(350),px(226),px(65),px(26),filters&&advancedMode_);
        place(driverCombo_[1],m+px(420),px(226),std::max(px(150),cw-px(420)),px(250),filters&&advancedMode_);
        place(previewBack_,m+px(164),px(88),px(154),px(36),previewPage);
        place(setupRun_,m,px(88),px(160),px(36),setupPage);
        place(queueVerify_,m+px(172),px(88),px(130),px(36),setupPage);
        place(queueRemove_,m+px(314),px(88),px(130),px(36),setupPage);
        place(queueClear_,m+px(456),px(88),px(140),px(36),setupPage);
        for(auto control:{queueVerify_,queueRemove_,queueClear_})EnableWindow(control,!setupRunning_);
        place(historyRestore_,m,px(88),px(184),px(36),historyPage);
        place(historyRefresh_,m+px(194),px(88),px(110),px(36),historyPage);
        place(launch_,m,px(88),px(185),px(38),hardwarePage);
        place(packToolList_,m,px(139),std::max(px(230),cw-px(400)),px(260),hardwarePage);
        place(packOpen_,end-px(386),px(137),px(126),px(34),hardwarePage);
        place(cruOpen_,end-px(250),px(137),px(66),px(34),hardwarePage);
        place(inventoryButton_,end-px(174),px(137),px(174),px(34),hardwarePage);
        place(packModes_[0],0,0,0,0,false);place(packModes_[2],0,0,0,0,false);
        place(packModes_[1],m+px(198),px(88),px(140),px(38),hardwarePage&&advancedMode_);
        place(irqNavButton_,m+px(350),px(88),px(130),px(38),hardwarePage&&advancedMode_);
        place(packRefreshButton_,end-px(110),px(88),px(110),px(36),hardwarePage||appsPage||nvidiaPage);
        place(packAppList_,m,px(90),std::max(px(210),cw-px(590)),px(270),appsPage);
        place(packAppInstall_,end-px(574),px(88),px(140),px(36),appsPage);
        place(setupAddApp_,end-px(424),px(88),px(140),px(36),appsPage);
        place(appStoreButton_,end-px(274),px(88),px(74),px(36),appsPage);
        place(appRemoveButton_,end-px(190),px(88),px(80),px(36),appsPage);
        place(nvidiaApply_,m,px(88),px(140),px(36),nvidiaPage);
        place(nvidiaCheck_,m+px(150),px(88),px(140),px(36),nvidiaPage);
        place(nvidiaUndo_,m+px(300),px(88),px(140),px(36),nvidiaPage);
        for(size_t i=0;i<6;++i) {
            int col=static_cast<int>(i%3),row=static_cast<int>(i/3),tile=(cw-px(24))/3;
            place(systemButtons_[i],m+col*(tile+px(12)),px(88+row*46),tile,px(36),systemPage);
        }
        place(windowsTools_,m,px(184),px(170),px(36),systemPage);
        place(addV4_,m,px(136),px(150),px(32),nvidiaPage);
        place(addDriver_,m+px(162),px(136),px(150),px(32),nvidiaPage);
        place(baselineButton_,m,px(88),px(180),px(36),page_==Page::Report&&reportHasBaseline_);
        place(eyeVisibleButton_,m+px(182),px(184),px(150),px(36),systemPage);
        place(eyeMotionButton_,m+px(344),px(184),px(160),px(36),systemPage);
        const int top=contentTop(),bottom=h-px(48);
        const int left=std::clamp(cw*55/100,px(370),std::max(px(370),cw-px(330)-gap));
        const int rightX=m+left+gap,right=end-rightX;
        place(settings_,m,top,left,bottom-top,settingsPage);
        place(devices_,m,top,left,bottom-top,devicePage);
        place(setupList_,m,top,left,bottom-top,setupPage);
        place(historyList_,m,top,left,bottom-top,historyPage);
        const bool card=settingsPage&&!editing_;
        place(technicalButton_,rightX,top,px(120),px(30),card);
        setText(technicalButton_,technicalDetails_?tr(L"Hide details"):tr(L"Details"));
        place(editorButton_,rightX+px(130),top,px(120),px(30),settingsPage&&advancedMode_);
        setText(editorButton_,editing_?tr(L"Close editor"):tr(L"Edit values"));
        place(undoCardButton_,rightX, bottom-px(34),px(130),px(30),settingsPage);
        setText(undoCardButton_,editing_?tr(L"Undo value"):tr(L"Undo tweak"));
        const auto selected=settingsRow();
        EnableWindow(undoCardButton_,selected>=0&&hasRestorePoint(working_[selected]));
        const bool editor=settingsPage&&editing_&&advancedMode_;
        const int infoTop=settingsPage?top+px(44):devicePage&&cpuRows()?top+px(56+cpuRows()*27):top;
        place(details_,rightX,infoTop,right,bottom-infoTop-(editor?px(112):settingsPage?px(46):0),!fullPage);
        place(parameter_,rightX,bottom-px(105),right,px(240),editor);
        place(valueInput_,rightX,bottom-px(70),std::max(px(80),right-px(230)),px(29),editor);
        place(stage_,end-px(224),bottom-px(70),px(64),px(29),editor);
        place(remove_,end-px(152),bottom-px(70),px(72),px(29),editor);
        place(reset_,end-px(72),bottom-px(70),px(72),px(29),editor);
        place(journal_,m,top,cw,bottom-top,fullPage&&!systemPage&&(!hardwarePage||showPackContents_));
        const int stateWidth=left>=px(750)?px(170):px(130),typeWidth=left>=px(750)?px(190):px(145);
        ListView_SetColumnWidth(settings_,0,std::max(px(100),left-stateWidth-typeWidth-px(65)));
        ListView_SetColumnWidth(settings_,1,stateWidth);ListView_SetColumnWidth(settings_,2,typeWidth);ListView_SetColumnWidth(settings_,3,px(42));
        ListView_SetColumnWidth(devices_,0,std::max(px(150),left-px(200)));ListView_SetColumnWidth(devices_,1,px(180));
        for(auto control:{setupList_,historyList_}){ListView_SetColumnWidth(control,0,std::max(px(150),left-px(150)));ListView_SetColumnWidth(control,1,px(130));}
        const int tile=(right-px(24))/8;
        for(size_t i=0;i<processors_.size()&&processors_[i];++i)place(processors_[i],rightX+px(12)+(i%8)*tile,top+px(8+(i/8)*27),tile-px(4),px(23),devicePage);
        place(applyIrq_,m,px(88),px(134),px(36),devicePage);
        place(checkIrq_,m+px(144),px(88),px(110),px(36),devicePage);
        place(undoIrq_,m+px(264),px(88),px(80),px(36),devicePage);
        place(loadIrq_,m+px(354),px(88),px(110),px(36),devicePage);
        place(saveIrq_,m+px(474),px(88),px(110),px(36),devicePage);
        place(progress_,m,h-px(31),px(140),px(16),taskBusy_||setupRunning_);
        place(cancelWork_,end-px(170),h-px(37),px(170),px(30),(taskBusy_&&canCancel_)||setupRunning_);
        InvalidateRect(window_,nullptr,FALSE);
    }
    HWND inventoryButton_=nullptr,clearFiltersButton_=nullptr,irqNavButton_=nullptr,queueVerify_=nullptr,queueRemove_=nullptr,queueClear_=nullptr,windowsTools_=nullptr,addV4_=nullptr,addDriver_=nullptr;
    void paint() {
        PAINTSTRUCT ps{};auto dc=BeginPaint(window_,&ps);RECT r{};GetClientRect(window_,&r);
        bool large=false;const auto eye=eyeBounds(r,large);
        fill(dc,ps.rcPaint,black);
        RECT side{0,0,sidebarWidth(),r.bottom};fill(dc,side,RGB(14,15,18));
        fill(dc,{sidebarWidth()-1,0,sidebarWidth(),r.bottom},border);
        if(eyeVisible_)paintAsciiEye(dc,eye,eyeSmall_,false,eyeElapsed_);
        drawText(dc,L"TWEAK GRID",{px(18),px(68),sidebarWidth()-px(12),px(96)},white,title_,DT_SINGLELINE|DT_VCENTER);
        drawText(dc,L"0.12.2",{px(20),px(99),sidebarWidth()-px(20),px(118)},dim,small_,DT_SINGLELINE);
        const auto title=pageTitle();
        drawText(dc,title?title:tr(L"Tweaks"),{contentLeft(),px(20),r.right-px(130),px(56)},white,title_,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);

        if(page_==Page::Settings||page_==Page::Preview){const auto count=checked().size();
            drawText(dc,tr(L"Selected: ")+std::to_wstring(count),{contentLeft()+px(390),px(137),r.right-px(24),px(169)},dim,small_,DT_RIGHT|DT_SINGLELINE|DT_END_ELLIPSIS);}
        if(!footer_.empty()&&footer_!=tr(L"Ready"))drawText(dc,footer_,{contentLeft()+((taskBusy_||setupRunning_)?px(154):0),r.bottom-px(35),r.right-px((taskBusy_||setupRunning_)?205:24),r.bottom-px(7)},dim,small_,DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        EndPaint(window_,&ps);
    }
