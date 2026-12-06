    {L"mouse-accel", L"Pointer acceleration", L"Input", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"Mouse speed and both acceleration thresholds.", {
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseSpeed", L"0"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold1", L"0"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseThreshold2", L"0")
    }, Probe::Mouse},
    {L"keyboard-delay", L"Key repeat delay", L"Input", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"KeyboardDelay. The session value is also read through Windows.", {
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Keyboard", L"KeyboardDelay", L"0")
    }, Probe::Keyboard},
    {L"keyboard-accessibility", L"Keyboard accessibility", L"Input", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"Sticky Keys, Filter Keys and Toggle Keys.", {
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\StickyKeys", L"Flags", L"506"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\Keyboard Response", L"Flags", L"122"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\Keyboard Response", L"AutoRepeatDelay", L"0"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\Keyboard Response", L"AutoRepeatRate", L"0"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\Keyboard Response", L"BounceTime", L"0"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\Keyboard Response", L"DelayBeforeAcceptance", L"0"),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\ToggleKeys", L"Flags", L"58")
    }},
    {L"hover-zero", L"Mouse hover time (0 ms)", L"Input", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"MouseHoverTime from the base profile.", {
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseHoverTime", L"0")
    }, Probe::Hover},
    {L"hover-one", L"Mouse hover time (1 ms)", L"Input", Restart::SignIn, L"TWEAKS/GENERAL/Minimize Mouse Hover Time.bat", L"MouseHoverTime from the separate hover script.", {
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"MouseHoverTime", L"1")
    }, Probe::Hover},
    {L"controller-cursor", L"Controller cursor interval", L"Input", Restart::Boot, L"TWEAKS/GENERAL/6 base.bat", L"Sets CursorUpdateInterval. Driver behavior is hardware dependent.", {
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Input\\Settings\\ControllerProcessor\\CursorSpeed", L"CursorUpdateInterval", 1u)
    }},
    {L"raw-mouse", L"Raw mouse throttle", L"Input", Restart::SignIn, L"TWEAKS/SOFT-RT/TOOLS/50-hz.reg", L"RawMouseThrottleDuration from 50-hz.reg. This is not the USB polling rate.", {
        dword(HKEY_CURRENT_USER, L"Control Panel\\Mouse", L"RawMouseThrottleDuration", 0x00000014u)
    }},
    {L"privacy-capabilities", L"App permissions", L"Privacy", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"ConsentStore entries for location, contacts, libraries and other capabilities.", {
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\appDiagnostics", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\appointments", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\broadFileSystemAccess", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\chat", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\contacts", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\documentsLibrary", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\email", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\location", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\phoneCall", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\phoneCallHistory", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\picturesLibrary", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\radios", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\userAccountInformation", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\userDataTasks", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\userNotificationListener", L"Value", L"Deny"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\videosLibrary", L"Value", L"Deny")
    }},
    {L"privacy-recommendations", L"Content suggestions", L"Privacy", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"ContentDeliveryManager and app launch tracking.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Start_TrackProgs", 0u),
        dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-338393Enabled", 0u),
        dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-353694Enabled", 0u),
        dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager", L"SubscribedContent-353696Enabled", 0u)
    }},
    {L"privacy-input", L"Typing and inking", L"Privacy", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"Typing insights, personalization and TabletTip settings.", {
        dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\CPSS\\Store\\InkingAndTypingPersonalization", L"Value", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Personalization\\Settings", L"AcceptedPrivacyPolicy", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Input\\Settings", L"InsightsEnabled", 0u),
        dword(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\TabletTip\\1.7", L"EnableAutocorrection", 0u),
        dword(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\TabletTip\\1.7", L"EnableSpellchecking", 0u)
    }},
    {L"privacy-feedback", L"Feedback prompts", L"Privacy", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"Sets NumberOfSIUFInPeriod.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Siuf\\Rules", L"NumberOfSIUFInPeriod", 0u)
    }},
    {L"privacy-search", L"Search settings", L"Privacy", Restart::SignIn, L"TWEAKS/GENERAL/6 base.bat", L"Cloud search, device history, highlights and SafeSearch.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\SearchSettings", L"SafeSearchMode", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\SearchSettings", L"IsMSACloudSearchEnabled", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\SearchSettings", L"IsAADCloudSearchEnabled", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\SearchSettings", L"IsDeviceSearchHistoryEnabled", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\SearchSettings", L"IsDynamicSearchBoxEnabled", 0u)
    }},
    {L"remote-help", L"Remote Assistance", L"System", Restart::Boot, L"TWEAKS/GENERAL/6 base.bat", L"Sets fAllowToGetHelp.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Remote Assistance", L"fAllowToGetHelp", 0u)
    }},
    {L"crash-control", L"Crash reporting", L"System", Restart::Boot, L"TWEAKS/GENERAL/6 base.bat", L"Controls reboot, dumps and system event logging after a crash.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\CrashControl", L"AutoReboot", 0u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\CrashControl", L"CrashDumpEnabled", 0u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\CrashControl", L"EnableLogFile", 0u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\CrashControl", L"LogEvent", 0u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\CrashControl", L"Overwrite", 0u)
    }},
    {L"explorer-folders", L"File Explorer", L"Appearance", Restart::SignIn, L"TWEAKS/GENERAL/9. windows-personalization-w11.bat", L"This PC, extensions, hidden files, recent files and sync prompts.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"LaunchTo", 1u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"HideFileExt", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Hidden", 1u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer", L"ShowFrequent", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer", L"ShowRecent", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"ShowSyncProviderNotifications", 0u)
    }},
    {L"dark-theme", L"Theme and accent", L"Appearance", Restart::SignIn, L"TWEAKS/GENERAL/9. windows-personalization-w11.bat", L"Dark mode, transparency and the gray accent palette.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"ColorPrevalence", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme", 0u),
        binary(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette", {0x6b, 0x6b, 0x6b, 0xff, 0x59, 0x59, 0x59, 0xff, 0x4c, 0x4c, 0x4c, 0xff, 0x3f, 0x3f, 0x3f, 0xff, 0x33, 0x33, 0x33, 0xff, 0x26, 0x26, 0x26, 0xff, 0x14, 0x14, 0x14, 0xff, 0x88, 0x17, 0x98, 0x00}),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"StartColorMenu", 4281545523u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentColorMenu", 4282335039u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\DWM", L"ColorizationColor", 3292479295u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\DWM", L"ColorizationAfterglow", 3292479295u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\DWM", L"AccentColor", 4282335039u)
    }},
    {L"visual-effects", L"Visual effects", L"Appearance", Restart::SignIn, L"TWEAKS/GENERAL/9. windows-personalization-w11.bat", L"Animations, thumbnails, menu delay and other visual settings.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VisualEffects", L"VisualFXSetting", 3u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"ListviewAlphaSelect", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"ListviewShadow", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"TaskbarAnimations", 0u),
        binary(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"UserPreferencesMask", {0x90, 0x12, 0x03, 0x80, 0x10, 0x00, 0x00, 0x00}),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\DWM", L"EnableAeroPeek", 0u),
        dword(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"ForegroundLockTimeout", 0u),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"MenuShowDelay", L"0"),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\DWM", L"AlwaysHibernateThumbnails", 0u),
        stringValue(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"MinAnimate", L"0")
    }},
    {L"taskbar-start", L"Taskbar and Start", L"Appearance", Restart::SignIn, L"TWEAKS/GENERAL/9. windows-personalization-w11.bat", L"Taskbar layout, Search, Widgets and Start recommendations.", {
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Dsh", L"AllowNewsAndInterests", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"ShowTaskViewButton", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Search", L"SearchboxTaskbarMode", 0u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\current\\device\\Start", L"AllowPinnedFolderSettings", 1u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\current\\device\\Start", L"AllowPinnedFolderSettings_ProviderSet", 1u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\current\\device\\Start", L"AllowPinnedFolderFileExplorer", 1u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\current\\device\\Start", L"AllowPinnedFolderFileExplorer_ProviderSet", 1u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\Explorer", L"HideRecentlyAddedApps", 1u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Start_TrackDocs", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Start_Layout", 1u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Start_IrisRecommendations", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Start_AccountNotifications", 0u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"TaskbarAl", 0u)
    }},
    {L"oem-info", L"OEM information", L"Appearance", Restart::SignIn, L"TWEAKS/GENERAL/9. windows-personalization-w11.bat", L"Sets OEM fields and RegisteredOrganization.", {
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation", L"Manufacturer", L"kelw1n"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation", L"SupportURL", L"k"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation", L"Model", L"Kelw1nOS"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation", L"SupportPhone", L"K"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"RegisteredOrganization", L"K")
    }},
    {L"pack-volume-label", L"Windows volume label", L"Appearance", Restart::None, L"TWEAKS/GENERAL/9. windows-personalization-w11.bat", L"Sets the label of the volume containing Windows to K.", {nativeTarget(NativeTarget::VolumeLabel, L"Windows volume", L"Label", stringData(L"K"))}},
    {L"pack-password-age", L"Local password expiry", L"System", Restart::None, L"TWEAKS/GENERAL/9. windows-personalization-w11.bat", L"Sets the maximum password age for local accounts to unlimited.", {nativeTarget(NativeTarget::PasswordAge, L"Local account policy", L"Maximum password age", number(MAXDWORD))}},
    {L"pack-usb-power", L"USB device power overrides", L"System", Restart::Boot, L"TWEAKS/GENERAL/Disable-All-Device-PowerSaving.bat", L"Sets existing power-management values for connected USB devices to zero.", {}},
    {L"pack-disk-index-feature", L"Disable Windows Search feature", L"Services", Restart::Boot, L"TWEAKS/GENERAL/Disable Disk Indexing.bat", L"Disables SearchEngine-Client-Package where the Windows image offers it.", {nativeTarget(NativeTarget::OptionalFeature, L"Windows Features", L"SearchEngine-Client-Package", number(0))}},
    {L"pack-task-ceip", L"Disable CEIP Consolidator task", L"Services", Restart::None, L"TWEAKS/GENERAL/Disable Scheduled Tasks.bat", L"Disables the individual task listed in the pack task backup.", {nativeTarget(NativeTarget::ScheduledTask, L"\\Microsoft\\Windows\\Customer Experience Improvement Program", L"Consolidator", number(0))}},
    {L"pack-task-dm", L"Disable Feedback client task", L"Services", Restart::None, L"TWEAKS/GENERAL/Disable Scheduled Tasks.bat", L"Disables the individual task listed in the pack task backup.", {nativeTarget(NativeTarget::ScheduledTask, L"\\Microsoft\\Windows\\Feedback\\Siuf", L"DmClient", number(0))}},
    {L"pack-task-dm-scenario", L"Disable Feedback scenario task", L"Services", Restart::None, L"TWEAKS/GENERAL/Disable Scheduled Tasks.bat", L"Disables the individual task listed in the pack task backup.", {nativeTarget(NativeTarget::ScheduledTask, L"\\Microsoft\\Windows\\Feedback\\Siuf", L"DmClientOnScenarioDownload", number(0))}},
    {L"pack-task-maps", L"Disable Offline Maps update task", L"Services", Restart::None, L"TWEAKS/GENERAL/Disable Scheduled Tasks.bat", L"Disables the individual task listed in the pack task backup.", {nativeTarget(NativeTarget::ScheduledTask, L"\\Microsoft\\Windows\\Maps", L"MapsUpdateTask", number(0))}},
    {L"pack-task-feedback-toast", L"Disable Performance feedback prompt task", L"Services", Restart::None, L"TWEAKS/GENERAL/Disable Scheduled Tasks.bat", L"Disables the individual task listed in the pack task backup.", {nativeTarget(NativeTarget::ScheduledTask, L"\\Microsoft\\Windows\\PerformanceTrace", L"ShowFeedbackToast", number(0))}},
    {L"pack-task-wer", L"Disable Windows Error Reporting task", L"Services", Restart::None, L"TWEAKS/GENERAL/Disable Scheduled Tasks.bat", L"Disables the individual task listed in the pack task backup.", {nativeTarget(NativeTarget::ScheduledTask, L"\\Microsoft\\Windows\\Windows Error Reporting", L"QueueReporting", number(0))}},
    {L"pack-task-xbox-save", L"Disable Xbox Game Save task", L"Services", Restart::None, L"TWEAKS/GENERAL/Disable Scheduled Tasks.bat", L"Disables the individual task listed in the pack task backup.", {nativeTarget(NativeTarget::ScheduledTask, L"\\Microsoft\\XblGameSave", L"XblGameSaveTask", number(0))}},
    {L"context-menu", L"Classic context menu", L"Appearance", Restart::SignIn, L"TWEAKS/GENERAL/Enable Old Context Menu (Windows 10 Style).bat", L"Sets the Explorer CLSID override. Support varies by Windows build.", {stringValue(HKEY_CURRENT_USER, L"Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32", L"", L"")}},
    {L"game-dvr", L"Game DVR", L"Graphics", Restart::SignIn, L"TWEAKS/GENERAL/DISABLE-GAMEBAR.bat", L"User and machine capture settings.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", 0u),
        dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", 0u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\GameDVR", L"AllowGameDVR", 0u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\PolicyManager\\default\\ApplicationManagement\\AllowGameDVR", L"value", 0u)
    }},
    {L"fse", L"Fullscreen behavior", L"Graphics", Restart::SignIn, L"TWEAKS/SOFT-RT/TOOLS/FSE.reg", L"GameConfigStore flags for legacy fullscreen behavior.", {
        dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_DXGIHonorFSEWindowsCompatible", 0x00000001u),
        dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_HonorUserFSEBehaviorMode", 0x00000000u),
        dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_FSEBehaviorMode", 0x00000002u),
        dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_FSEBehavior", 0x00000002u),
        dword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_DSEBehavior", 0x00000002u)
    }},
    {L"mpo", L"DWM overlay mode", L"Graphics", Restart::Boot, L"TWEAKS/SOFT-RT/TOOLS/Disable MPO.bat", L"Sets OverlayTestMode. Registry readback does not measure active MPO planes.", {
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\Dwm", L"OverlayTestMode", 5u)
    }},
    {L"interrupt-steering", L"Interrupt steering", L"IRQ / Timers", Restart::Boot, L"TWEAKS/SOFT-RT/TOOLS/Disable-Interrupt-Steering.reg", L"Sets InterruptSteeringFlags.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel", L"InterruptSteeringFlags", 0x00000001u)
    }},
    {L"timer-serialization", L"Timer expiration", L"IRQ / Timers", Restart::Boot, L"TWEAKS/SOFT-RT/TOOLS/SerializeTimerExpiration-1.reg", L"Sets SerializeTimerExpiration.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\kernel", L"SerializeTimerExpiration", 0x00000001u)
    }},
    {L"priority-separation", L"Scheduler quantum (0x18)", L"IRQ / Timers", Restart::Boot, L"TWEAKS/SOFT-RT/TOOLS/Win32PrioritySeparation-18.reg", L"Long fixed quantum with no foreground quantum boost.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\PriorityControl", L"Win32PrioritySeparation", 0x00000018u)
    }},
    {L"mmcss-off", L"MMCSS disabled", L"Services", Restart::Boot, L"TWEAKS/SOFT-RT/TOOLS/DISABLE-MMCSS.reg", L"Sets the service startup type. The live service status is shown separately.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\MMCSS", L"Start", 0x00000004u)
    }, Probe::Mmcss},
    {L"mmcss-on", L"MMCSS automatic", L"Services", Restart::Boot, L"TWEAKS/SOFT-RT/TOOLS/ENABLE-MMCSS.reg", L"Sets the service startup type. The live service status is shown separately.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\MMCSS", L"Start", 0x00000002u)
    }, Probe::Mmcss},
    {L"mmcss-profile", L"MMCSS audio profile", L"Services", Restart::Boot, L"TWEAKS/SOFT-RT/TOOLS/LLC-OPTIMIZED-MMCSS-SETTINGS.reg", L"Multimedia scheduler and audio task settings.", {
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NoLazyMode", 0x00000000u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", 0x0000000au),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"LazyModeTimeout", 0xffffffffu),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"SchedulerPeriod", 0x000f4240u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"IdleDetectionCycles", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"SchedulerTimerResolution", 0x00002710u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Audio", L"Priority", 0x00000001u),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Audio", L"Scheduling Category", L"Medium"),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Audio", L"Priority When Yielded", 0x00000010u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Pro Audio", L"Priority", 0x00000001u),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Pro Audio", L"Scheduling Category", L"Medium"),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Pro Audio", L"Priority When Yielded", 0x00000010u),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Playback", L"Priority", 0x00000001u),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Playback", L"Scheduling Category", L"Medium"),
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Playback", L"Priority When Yielded", 0x00000010u)
    }},
    {L"cimom-events", L"WMI event logging", L"Services", Restart::Boot, L"TWEAKS/GENERAL/Disable CIMOM Events (breaks EasyBCD).bat", L"Disables CIMOM events. EasyBCD may be affected.", {
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Wbem\\CIMOM", L"EnableEvents", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Microsoft\\WBEM\\CIMOM", L"EnableEvents", L"0")
    }},
    {L"perf-counters", L"Performance counters", L"Services", Restart::Boot, L"TWEAKS/GENERAL/Disable Performance Counters (breaks perfmon.exe, resmon.exe).bat", L"Disables Perflib counters. PerfMon and Resource Monitor may be affected.", {
        dword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Perflib", L"Disable Performance Counters", 1u)
    }},
    {L"pow-menu", L".pow import menu", L"System", Restart::SignIn, L"TWEAKS/SOFT-RT/TOOLS/Power_Plan_Import.reg", L"Adds the .pow file association and import action.", {
        stringValue(HKEY_CLASSES_ROOT, L".pow", L"", L"Power Plan"),
        stringValue(HKEY_CLASSES_ROOT, L".pow", L"FriendlyTypeName", L"Power Plan"),
        stringValue(HKEY_CLASSES_ROOT, L".pow\\DefaultIcon", L"", L"%SystemRoot%\\System32\\powercfg.cpl,-202", REG_EXPAND_SZ),
        stringValue(HKEY_CLASSES_ROOT, L".pow\\shell\\Import\\command", L"", L"powercfg /import \"%1\"")
    }},
    {L"uwp-background", L"Background apps (user)", L"Privacy", Restart::SignIn, L"TWEAKS/GENERAL/4.1 uwp-apps-w11.bat", L"Two user settings from the supplied script.", {
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications", L"GlobalUserDisabled", 1u),
        dword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Search", L"BackgroundAppGlobalToggle", 0u)
    }},
    {L"pack-net-offload", L"Global network offload", L"Network", Restart::Boot, L"TWEAKS/NETWOKR-ADAPTER/NETWORK-TWEAKS.ps1", L"Enables TCP receive segment coalescing and disables packet coalescing filters.", {offloadTarget(Offload::ReceiveSegment, 1), offloadTarget(Offload::PacketFilter, 0)}},
    {L"pack-nic-power", L"Ethernet power saving", L"Network", Restart::Boot, L"TWEAKS/NETWOKR-ADAPTER/DISABLE-POWERSAVING.reg", L"Applies driver-advertised settings from the power-saving profile to the identified Ethernet adapter.", {
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*DeviceSleepOnDisconnect", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*WakeOnMagicPacket", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*WakeOnPattern", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*NicAutoPowerSaver", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EEELinkAdvertisement", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableModernStandby", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnablePowerManagement", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnablePME", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ForceWakeFromMagicPacketOnModernStandby", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WakeFromS5", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WakeOn", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WakeOnLink", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"LinkNegotiationProcess", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WaitForValidPhyIDRead", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WaitAutoNegComplete", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"SleepWhileWaiting", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableETW", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"OBFFEnabled", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ULPMode", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"I218DisablePLLShut", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"I218DisablePLLShutGiga", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"I219DisableK1Off", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DisableDelayedPowerUp", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*EEE", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DisableIntelRST", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DisablePhyReset", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ForceHostExitUlp", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ForceLtrValue", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableDisconnectedStandby", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DMACoalescing", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableWakeOnManagmentOnTCO", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnablePHYFlexibleSpeed", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnablePHYWakeUp", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableD0PHYFlexibleSpeed", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableSavePowerNow", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"AutoPowerSaveModeEnabled", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"SipsEnabled", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WakeOnFastStartup", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ReduceSpeedOnPowerDown", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*EnableDynamicPowerGating", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableD3ColdInS0", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*SSIdleTimeout", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*SSIdleTimeoutScreenOff", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"SSIdleTimeoutMS", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"LatencyToleranceReporting", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*SelectiveSuspend", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*IdleRestriction", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"AdvancedEEE", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ASPM", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"CLKREQ", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EEEPlus", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableAspm", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DynamicLTR", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableGreenEthernet", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"GigaLite", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"PowerDownPll", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"PowerSavingMode", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WolShutdownLinkSpeed", L"2"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"LTROBFF", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"S0MgcPkt", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"S5WakeOnLan", L"0"),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"HwOption", 0x00C00000u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"HwOptionV2", 0x00000004u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"HwOptionV3", 0x00040000u)
    }, Probe::Registry, Binding::Ethernet},
    {L"pack-nic-performance", L"Ethernet queues and offloads", L"Network", Restart::Boot, L"TWEAKS/NETWOKR-ADAPTER/OPTIMIZE-NETWORKING.reg", L"Applies supported settings for RSS, buffers, offloads and moderation on the identified Ethernet adapter.", {
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*EncapsulatedPacketTaskOffloadNvgre", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*EncapsulatedPacketTaskOffloadVxlan", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*EncapsulatedPacketTaskOffload", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*IPChecksumOffloadIPv4", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*LsoV1IPv4", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*LsoV2IPv4", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*LsoV2IPv6", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*TCPChecksumOffloadIPv4", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*TCPChecksumOffloadIPv6", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*UDPChecksumOffloadIPv4", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*UDPChecksumOffloadIPv6", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*IPsecOffloadV1IPv4", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*IPsecOffloadV2", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*IPsecOffloadV2IPv4", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*TCPConnectionOffloadIPv4", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*TCPConnectionOffloadIPv6", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*TCPUDPChecksumOffloadIPv4", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*TCPUDPChecksumOffloadIPv6", L"3"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*UsoIPv4", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*UsoIPv6", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"TeredoOffload", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*QoSOffload", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*Rss", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*NumRssQueues", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"RssV2", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*VMQ", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"VMQSupported", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*FlowControl", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"FecMode", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*RscIPv4", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*RscIPv6", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ForceRscEnabled", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*UdpRsc", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*InterruptModeration", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"TxIntModeration", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"RxIntModeration", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*JumboPacket", L"1510"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DisableLLDP", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*HeaderDataSplit", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"HDSplitAlways", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*ReceiveBuffers", L"4096"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"StoreBadPackets", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"RecvCompletionMethod", L"4"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"AsyncReceiveIndicate", L"2"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ThreadedDpcEnable", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*TransmitBuffers", L"4096"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DropHighlyFragmentedPacket", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"EnableCoalesce", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"TxThreadedDpcEnable", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"SendCompletionMethod", L"2"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ThreadPoll", L"200000"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*PacketCoalescing", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*PacketDirect", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*NdisPoll", L"1"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*NetworkDirect", L"0"),
        stringValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"*SRIOV", L"0")
    }, Probe::Registry, Binding::Ethernet},
    {L"pack-ndis-power", L"NDIS suspend and logging overrides", L"Network", Restart::Boot, L"TWEAKS/NETWOKR-ADAPTER/OPTIMIZE-NETWORKING.reg", L"Applies the suspend, SleepStudy and logging values from the NDIS Parameters section.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\NDIS\\Parameters", L"NoPauseOnSuspend", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\NDIS\\Parameters", L"DebugLoggingMode", 0x00000000u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\NDIS\\Parameters", L"EnableNicAutoPowerSaverInSleepStudy", 0x00000000u)
    }},
    {L"pack-nic-link-reset", L"Remove Ethernet link overrides", L"Network", Restart::Boot, L"TWEAKS/NETWOKR-ADAPTER/FIX-LINK-SPEED.reg", L"Removes listed optional link-negotiation overrides from the identified Ethernet adapter.", {
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"LinkNegotiationProcess"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WaitAutoNegComplete"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"WaitForValidPhyIDRead"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"SleepWhileWaiting"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"DisablePhyReset"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ForceHostExitUlp"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"ForceLtrValue"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"LatencyToleranceReporting"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"HwOption"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"HwOptionV2"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4D36E972-E325-11CE-BFC1-08002bE10318}\\0000", L"HwOptionV3")
    }, Probe::Registry, Binding::Ethernet},
    {L"pack-nvidia-pstate", L"NVIDIA dynamic P-state", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/Nvidia Profile Inspector/DisableDynamicPstate.reg", L"Sets DisableDynamicPstate for the installed NVIDIA GPU.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"DisableDynamicPstate", 0x00000001u)
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-power", L"NVIDIA PowerMizer profile", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg", L"Applies the PowerMizer and P-state subset of the supplied NVIDIA profile.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"DisableDynamicPstate", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerEnable", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerLevel", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerLevelAC", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerHardLevel", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerHardLevelAC", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerDefault", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerDefaultAC", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"DisableAsyncPstates", 0x00000001u)
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-power-reset", L"Remove NVIDIA PowerMizer overrides", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/RESET-DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg", L"Removes the corresponding PowerMizer and P-state values from the installed NVIDIA GPU.", {
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"DisableDynamicPstate"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerEnable"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerLevel"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerLevelAC"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerHardLevel"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerHardLevelAC"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerDefault"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"PowerMizerDefaultAC"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"DisableAsyncPstates")
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-idle", L"NVIDIA idle and PCIe power overrides", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg", L"Writes selected driver-specific idle and PCIe power overrides for the installed NVIDIA GPU.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableGpuASPMFlags", 0x00000003u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmClkPowerOffDramPllWhenUnused", 0x00000000u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmMIONoPowerOff", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmOverrideIdleSlowdownSettings", 0x00000000u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmOptp2LowerMclk", 0x00000000u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMGC6Feature", 0x000aa800u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMGC6Parameters", 0x0000003fu)
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-reset-extra", L"Remove other NVIDIA driver overrides", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/RESET-DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg", L"Removes the remaining override names listed in the pack reset file.", {
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmDisableACPI"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableGpuASPMFlags"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMPowerFeature"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMPowerFeature2"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMOPSB"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmClkPowerOffDramPllWhenUnused"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmMIONoPowerOff"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMClkSlowDown"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RM2779240"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmOverrideIdleSlowdownSettings"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmPmgrPwrPolicyOverride"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmPerfCfOverride"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmRcWatchdog"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMHdcpKeyglobZero"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmThermPolicySwSlowdownOverride"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmThermPolicyOverride"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmPerfCfPolicyOverrides"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"MaxPerfWithPerfMon"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RM572548"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmOptp2LowerMclk"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"VarBusLinkWidth"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableOptimalPowerForPadlinkPll"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMGC6Feature"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMGC6Parameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMForceRtd3D3Hot"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMElpgStateOnInit"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmPgCtrlParameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmDwbMscg"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmDisableVblankMscg"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmLpwrCtrlMsLtcParameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmLpwrCtrlMsDifrSwAsrParameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmLpwrCtrlMsDifrCgParameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmPgCtrlDiParameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmPgCtrlGrParameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmLpwrCtrlGrRgParameters"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMIntrDetailedLogs"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMNvTelemetryCollection"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMNvTelemetryTest"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMNvLog"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMPcieLtrOverride"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmFbhubRelaxedOrderingOverride"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmEnableRmTaskWatchcat"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmGlobalPoisonOverride"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RmDisableGlobalCeUtils"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDiWakeupTimer"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMOnDemandVBlank")
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-ecc", L"NVIDIA error handling overrides", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/DISABLE-ECC-AND-ERROR-DETECTION.reg", L"Writes the pack error handling values for the installed GPU.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMAERRForceDisable", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableRCOnDBE", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMAERRHandling", 0x00000000u)
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-ecc-reset", L"Remove NVIDIA ECC and error overrides", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/RESET-DISABLE-ECC-AND-ERROR-DETECTION.reg", L"Removes all listed ECC and error handling values from the installed NVIDIA GPU.", {
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMAERRForceDisable"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMNoECCFuseCheck"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableRCOnDBE"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RM1441072"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMAERRHandling"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMChkSuppl200405980Driv")
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-scrub", L"NVIDIA memory scrubber overrides", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/DISABLE-SCRUBBERS.reg", L"Writes the pack memory scrubber values for the installed NVIDIA GPU.", {
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMNoECCFBScrub", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableScrubOnFree", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableAsyncMemScrub", 0x00000001u),
        dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableFastScrubber", 0x00000001u)
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-nvidia-scrub-reset", L"Remove NVIDIA scrubber overrides", L"Graphics", Restart::Boot, L"DRIVERS/NVIDIA-GPU-DRIVER/NVIDIA/RESET-DISABLE-SCRUBBERS.reg", L"Removes the values listed in the original scrubber reset profile.", {
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMNoECCFBScrub"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableScrubOnFree"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableAsyncMemScrub"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMDisableFastScrubber"),
        absent(HKEY_LOCAL_MACHINE, L"SYSTEM\\ControlSet001\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\0000", L"RMUcodeEncryption")
    }, Probe::Registry, Binding::Nvidia},
    {L"pack-service-dps", L"Disable Diagnostic Policy Service", L"Services", Restart::Boot, L"TWEAKS/GENERAL/DISABLE-SERVICES.reg", L"Disables startup for the built-in diagnostic service.", {
        serviceTarget(dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\DPS", L"Start", 0x00000004u))
    }},
    {L"pack-service-themes", L"Disable Themes service", L"Services", Restart::Boot, L"TWEAKS/GENERAL/DISABLE-SERVICES.reg", L"Disables startup for desktop theme support.", {
        serviceTarget(dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Themes", L"Start", 0x00000004u))
    }},
    {L"pack-service-spooler", L"Disable Print Spooler", L"Services", Restart::Boot, L"TWEAKS/GENERAL/DISABLE-SERVICES.reg", L"Disables startup for printing.", {
        serviceTarget(dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Spooler", L"Start", 0x00000004u))
    }},
    {L"pack-service-search", L"Disable Windows Search service", L"Services", Restart::Boot, L"TWEAKS/GENERAL/DISABLE-SERVICES.reg", L"Disables startup for Windows Search indexing.", {
        serviceTarget(dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\WSearch", L"Start", 0x00000004u))
    }},
    {L"pack-service-radio", L"Disable Radio Management", L"Services", Restart::Boot, L"TWEAKS/GENERAL/DISABLE-SERVICES.reg", L"Disables startup for radio management.", {
        serviceTarget(dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\RmSvc", L"Start", 0x00000004u))
    }},
    {L"pack-service-rdp", L"Disable Remote Desktop Configuration", L"Services", Restart::Boot, L"TWEAKS/GENERAL/DISABLE-SERVICES.reg", L"Disables startup for Remote Desktop Configuration.", {
        serviceTarget(dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\SessionEnv", L"Start", 0x00000004u))
    }},
    {L"pack-service-gameinput", L"Disable GameInput service", L"Services", Restart::Boot, L"TWEAKS/GENERAL/DISABLE-SERVICES.reg", L"Disables startup for GameInput.", {
        serviceTarget(dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\GameInputSvc", L"Start", 0x00000004u))
    }},
