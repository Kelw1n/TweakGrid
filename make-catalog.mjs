import fs from 'node:fs';
import path from 'node:path';

const root = process.argv[2] ?? 'D:/WINDOWS';
const general = 'TWEAKS/GENERAL/';
const tools = 'TWEAKS/SOFT-RT/TOOLS/';
const bySource = new Map();
const registry = new Map([
  ['HKCU', 'HKEY_CURRENT_USER'], ['HKLM', 'HKEY_LOCAL_MACHINE'],
  ['HKCR', 'HKEY_CLASSES_ROOT'],
]);
const quote = s => 'L' + JSON.stringify(s);
const bytes = hex => '{' + (hex.match(/../g) ?? []).map(b => '0x' + b).join(', ') + '}';
const cpp = (r, k, n, kind, value) => {
  r = registry.get(r) ?? r;
  const args = [r, quote(k), quote(n)].join(', ');
  if (kind === 'REG_DWORD') return `dword(${args}, ${value}u)`;
  if (kind === 'REG_SZ') return `stringValue(${args}, ${quote(value)})`;
  if (kind === 'REG_EXPAND_SZ') return `stringValue(${args}, ${quote(value)}, REG_EXPAND_SZ)`;
  if (kind === 'REG_BINARY') return `binary(${args}, ${bytes(value)})`;
  if (kind === 'DELETE') return `absent(${args})`;
  throw Error(kind);
};
const read = file => {
  const data = fs.readFileSync(path.join(root, file));
  return (data[0] === 255 && data[1] === 254 ? data.toString('utf16le') : data.toString('utf8'))
    .replace(/^\uFEFF/, '').replace(/\\\r?\n\s+/g, '');
};
function parse(file) {
  if (bySource.has(file)) return bySource.get(file);
  let key;
  const list = [];
  for (const line of read(file).split(/\r?\n/)) {
    let m;
    if (file.toLowerCase().endsWith('.bat')) {
      m = /^\s*reg(?:\.exe)? add "([^\\]+)\\([^"]+)" \/v "([^"]+)" \/t (REG_\w+) \/d (?:"([^"]*)"|(\S+)) \/f\s*$/i.exec(line);
      if (m) list.push({r:m[1], k:m[2], n:m[3], kind:m[4], value:m[5] ?? m[6]});
      continue;
    }
    m = /^\[([^\\]+)\\([^\]]+)\]/.exec(line);
    if (m) { key = [m[1], m[2]]; continue; }
    m = /^(@|"(?:\\.|[^"])*")=(.*)$/.exec(line);
    if (!m) continue;
    const n = m[1] === '@' ? '' : JSON.parse(m[1]);
    const v = m[2].trim();
    const data = {r:key[0], k:key[1], n};
    if (v.startsWith('dword:')) list.push({...data, kind:'REG_DWORD', value: '0x' + v.slice(6)});
    else if (v.startsWith('"')) list.push({...data, kind:'REG_SZ', value:JSON.parse(v)});
    else if (v === '-') list.push({...data, kind:'DELETE', value:''});
    else if (v.startsWith('hex(2):')) list.push({...data, kind:'REG_EXPAND_SZ', value: Buffer.from(v.slice(7).replaceAll(',', ''), 'hex').toString('utf16le').replace(/\0$/, '')});
    else throw Error(`${file} -> ${line}`);
  }
  if (!list.length) throw Error(`Empty: ${file}`);
  bySource.set(file, list);
  return list;
}
const catalog = [];
function add(id, title, group, restart, source, description, filter = () => true, extra = '', convert = x => x) {
  const definitions = parse(source).filter(filter);
  if (!definitions.length) throw Error(`Empty filter: ${id}`);
  const fields = definitions.map(({r,k,n,kind,value}) => convert(cpp(r,k,n,kind,value)));
  catalog.push(`    {${[id,title,group].map(quote).join(', ')}, Restart::${restart}, ${quote(source)}, ${quote(description)}, {\n        ${fields.join(',\n        ')}\n    }${extra}},`);
}
const b = general + '6 base.bat';
const p = general + '9. windows-personalization-w11.bat';
const input = 'Input';
const look = 'Appearance';
const privacy = 'Privacy';
const system = 'System';
const play = 'Graphics';
const latency = 'IRQ / Timers';
const service = 'Services';
const signIn = 'SignIn';
const boot = 'Boot';
const named = (...names) => x => names.includes(x.n);
function native(id, title, group, restart, source, detail, nativeType, itemPath, name, value) {
  catalog.push('    {' + [id,title,group].map(quote).join(', ') + ', Restart::' + restart + ', ' +
    [source,detail].map(quote).join(', ') + ', {nativeTarget(NativeTarget::' + nativeType + ', ' +
    [itemPath,name].map(quote).join(', ') + ', ' + value + ')}},');
}
add('mouse-accel', 'Pointer acceleration', input, signIn, b, 'Mouse speed and both acceleration thresholds.', named('MouseSpeed','MouseThreshold1','MouseThreshold2'), ', Probe::Mouse');
add('keyboard-delay', 'Key repeat delay', input, signIn, b, 'KeyboardDelay. The session value is also read through Windows.', named('KeyboardDelay'), ', Probe::Keyboard');
add('keyboard-accessibility', 'Keyboard accessibility', input, signIn, b, 'Sticky Keys, Filter Keys and Toggle Keys.', x => x.k.includes('Accessibility'));
add('hover-zero', 'Mouse hover time (0 ms)', input, signIn, b, 'MouseHoverTime from the base profile.', named('MouseHoverTime'), ', Probe::Hover');
add('hover-one', 'Mouse hover time (1 ms)', input, signIn, general + 'Minimize Mouse Hover Time.bat', 'MouseHoverTime from the separate hover script.', () => true, ', Probe::Hover');
add('controller-cursor', 'Controller cursor interval', input, boot, b, 'Sets CursorUpdateInterval. Driver behavior is hardware dependent.', named('CursorUpdateInterval'));
add('raw-mouse', 'Raw mouse throttle', input, signIn, tools + '50-hz.reg', 'RawMouseThrottleDuration from 50-hz.reg. This is not the USB polling rate.');
add('privacy-capabilities', 'App permissions', privacy, signIn, b, 'ConsentStore entries for location, contacts, libraries and other capabilities.', x => x.k.includes('ConsentStore'));
add('privacy-recommendations', 'Content suggestions', privacy, signIn, b, 'ContentDeliveryManager and app launch tracking.', x => x.k.includes('ContentDeliveryManager') || x.n === 'Start_TrackProgs');
add('privacy-input', 'Typing and inking', privacy, signIn, b, 'Typing insights, personalization and TabletTip settings.', x => /CPSS|Personalization|TabletTip|Microsoft\\Input\\Settings$/.test(x.k));
add('privacy-feedback', 'Feedback prompts', privacy, signIn, b, 'Sets NumberOfSIUFInPeriod.', x => x.k.includes('Siuf'));
add('privacy-search', 'Search settings', privacy, signIn, b, 'Cloud search, device history, highlights and SafeSearch.', x => x.k.endsWith('SearchSettings'));
add('remote-help', 'Remote Assistance', system, boot, b, 'Sets fAllowToGetHelp.', x => x.k.endsWith('Remote Assistance'));
add('crash-control', 'Crash reporting', system, boot, b, 'Controls reboot, dumps and system event logging after a crash.', x => x.k.endsWith('CrashControl'));
add('explorer-folders', 'File Explorer', look, signIn, p, 'This PC, extensions, hidden files, recent files and sync prompts.', named('LaunchTo','HideFileExt','Hidden','ShowFrequent','ShowRecent','ShowSyncProviderNotifications'));
add('dark-theme', 'Theme and accent', look, signIn, p, 'Dark mode, transparency and the gray accent palette.', x => /Themes\\Personalize|Explorer\\Accent/.test(x.k) || /Colorization|^AccentColor$/.test(x.n));
add('visual-effects', 'Visual effects', look, signIn, p, 'Animations, thumbnails, menu delay and other visual settings.', named('VisualFXSetting','ListviewAlphaSelect','ListviewShadow','TaskbarAnimations','UserPreferencesMask','EnableAeroPeek','ForegroundLockTimeout','MenuShowDelay','AlwaysHibernateThumbnails','MinAnimate'));
add('taskbar-start', 'Taskbar and Start', look, signIn, p, 'Taskbar layout, Search, Widgets and Start recommendations.', named('ShowTaskViewButton','SearchboxTaskbarMode','AllowNewsAndInterests','AllowPinnedFolderSettings','AllowPinnedFolderSettings_ProviderSet','AllowPinnedFolderFileExplorer','AllowPinnedFolderFileExplorer_ProviderSet','HideRecentlyAddedApps','Start_TrackDocs','Start_Layout','Start_IrisRecommendations','Start_AccountNotifications','TaskbarAl'));
add('oem-info', 'OEM information', look, signIn, p, 'Sets OEM fields and RegisteredOrganization.', x => x.k.endsWith('OEMInformation') || x.n === 'RegisteredOrganization');
native('pack-volume-label', 'Windows volume label', look, 'None', p,
  'Sets the label of the volume containing Windows to K.', 'VolumeLabel', 'Windows volume', 'Label', 'stringData(L"K")');
native('pack-password-age', 'Local password expiry', system, 'None', p,
  'Sets the maximum password age for local accounts to unlimited.', 'PasswordAge', 'Local account policy',
  'Maximum password age', 'number(MAXDWORD)');
catalog.push('    {L"pack-usb-power", L"USB device power overrides", L"System", Restart::Boot, ' +
    quote(general + 'Disable-All-Device-PowerSaving.bat') +
    ', L"Sets existing power-management values for connected USB devices to zero.", {}},');
native('pack-disk-index-feature', 'Disable Windows Search feature', service, boot, general + 'Disable Disk Indexing.bat',
  'Disables SearchEngine-Client-Package where the Windows image offers it.', 'OptionalFeature',
  'Windows Features', 'SearchEngine-Client-Package', 'number(0)');
for (const [id, folder, task, title] of [
  ['ceip', 'Microsoft\\Windows\\Customer Experience Improvement Program', 'Consolidator', 'CEIP Consolidator task'],
  ['dm', 'Microsoft\\Windows\\Feedback\\Siuf', 'DmClient', 'Feedback client task'],
  ['dm-scenario', 'Microsoft\\Windows\\Feedback\\Siuf', 'DmClientOnScenarioDownload', 'Feedback scenario task'],
  ['maps', 'Microsoft\\Windows\\Maps', 'MapsUpdateTask', 'Offline Maps update task'],
  ['feedback-toast', 'Microsoft\\Windows\\PerformanceTrace', 'ShowFeedbackToast', 'Performance feedback prompt task'],
  ['wer', 'Microsoft\\Windows\\Windows Error Reporting', 'QueueReporting', 'Windows Error Reporting task'],
  ['xbox-save', 'Microsoft\\XblGameSave', 'XblGameSaveTask', 'Xbox Game Save task'],
]) {
  native('pack-task-' + id, 'Disable ' + title, service, 'None', general + 'Disable Scheduled Tasks.bat',
         'Disables the individual task listed in the pack task backup.', 'ScheduledTask', '\\' + folder, task, 'number(0)');
}
catalog.push('    {L"context-menu", L"Classic context menu", L"Appearance", Restart::SignIn, L"TWEAKS/GENERAL/Enable Old Context Menu (Windows 10 Style).bat", L"Sets the Explorer CLSID override. Support varies by Windows build.", {' +
  cpp('HKCU', 'Software\\Classes\\CLSID\\{86ca1aa0-34aa-4e8b-a509-50c905bae2a2}\\InprocServer32', '', 'REG_SZ', '') + '}},');
add('game-dvr', 'Game DVR', play, signIn, general + 'DISABLE-GAMEBAR.bat', 'User and machine capture settings.');
add('fse', 'Fullscreen behavior', play, signIn, tools + 'FSE.reg', 'GameConfigStore flags for legacy fullscreen behavior.');
add('mpo', 'DWM overlay mode', play, boot, tools + 'Disable MPO.bat', 'Sets OverlayTestMode. Registry readback does not measure active MPO planes.');
add('interrupt-steering', 'Interrupt steering', latency, boot, tools + 'Disable-Interrupt-Steering.reg', 'Sets InterruptSteeringFlags.');
add('timer-serialization', 'Timer expiration', latency, boot, tools + 'SerializeTimerExpiration-1.reg', 'Sets SerializeTimerExpiration.');
add('priority-separation', 'Scheduler quantum (0x18)', latency, boot, tools + 'Win32PrioritySeparation-18.reg', 'Long fixed quantum with no foreground quantum boost.');
add('mmcss-off', 'MMCSS disabled', service, boot, tools + 'DISABLE-MMCSS.reg', 'Sets the service startup type. The live service status is shown separately.', () => true, ', Probe::Mmcss');
add('mmcss-on', 'MMCSS automatic', service, boot, tools + 'ENABLE-MMCSS.reg', 'Sets the service startup type. The live service status is shown separately.', () => true, ', Probe::Mmcss');
add('mmcss-profile', 'MMCSS audio profile', service, boot, tools + 'LLC-OPTIMIZED-MMCSS-SETTINGS.reg', 'Multimedia scheduler and audio task settings.');
add('cimom-events', 'WMI event logging', service, boot, general + 'Disable CIMOM Events (breaks EasyBCD).bat', 'Disables CIMOM events. EasyBCD may be affected.');
add('perf-counters', 'Performance counters', service, boot, general + 'Disable Performance Counters (breaks perfmon.exe, resmon.exe).bat', 'Disables Perflib counters. PerfMon and Resource Monitor may be affected.');
add('pow-menu', '.pow import menu', system, signIn, tools + 'Power_Plan_Import.reg', 'Adds the .pow file association and import action.');
add('uwp-background', 'Background apps (user)', privacy, signIn, general + '4.1 uwp-apps-w11.bat', 'Two user settings from the supplied script.', x => x.r === 'HKCU');
const network = 'TWEAKS/NETWOKR-ADAPTER/';
const nvidia = 'DRIVERS/NVIDIA-GPU-DRIVER/';
const driver = x => /\\Control\\Class\\/i.test(x.k) && /^[\x20-\x7e]+$/.test(x.n);
const ethernet = ', Probe::Registry, Binding::Ethernet';
const gpu = ', Probe::Registry, Binding::Nvidia';
catalog.push('    {L"pack-net-offload", L"Global network offload", L"Network", Restart::Boot, ' +
    quote(network + 'NETWORK-TWEAKS.ps1') +
    ', L"Enables TCP receive segment coalescing and disables packet coalescing filters.", {' +
    'offloadTarget(Offload::ReceiveSegment, 1), offloadTarget(Offload::PacketFilter, 0)}},');
add('pack-nic-power', 'Ethernet power saving', 'Network', boot, network + 'DISABLE-POWERSAVING.reg',
    'Applies driver-advertised settings from the power-saving profile to the identified Ethernet adapter.', driver, ethernet);
add('pack-nic-performance', 'Ethernet queues and offloads', 'Network', boot, network + 'OPTIMIZE-NETWORKING.reg',
    'Applies supported settings for RSS, buffers, offloads and moderation on the identified Ethernet adapter.', driver, ethernet);
add('pack-ndis-power', 'NDIS suspend and logging overrides', 'Network', boot, network + 'OPTIMIZE-NETWORKING.reg',
    'Applies the suspend, SleepStudy and logging values from the NDIS Parameters section.',
    x => x.k.endsWith('\\NDIS\\Parameters') && named('NoPauseOnSuspend','DebugLoggingMode','EnableNicAutoPowerSaverInSleepStudy')(x));
add('pack-nic-link-reset', 'Remove Ethernet link overrides', 'Network', boot, network + 'FIX-LINK-SPEED.reg',
    'Removes listed optional link-negotiation overrides from the identified Ethernet adapter.', driver, ethernet);
add('pack-nvidia-pstate', 'NVIDIA dynamic P-state', play, boot, nvidia + 'Nvidia Profile Inspector/DisableDynamicPstate.reg',
    'Sets DisableDynamicPstate for the installed NVIDIA GPU.', x => x.k.endsWith('\\0000'), gpu);
const powerMizer = x => /^(PowerMizer|DisableAsyncPstates$|DisableDynamicPstate$)/i.test(x.n);
add('pack-nvidia-power', 'NVIDIA PowerMizer profile', play, boot, nvidia + 'NVIDIA/DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg',
    'Applies the PowerMizer and P-state subset of the supplied NVIDIA profile.', powerMizer, gpu);
add('pack-nvidia-power-reset', 'Remove NVIDIA PowerMizer overrides', play, boot, nvidia + 'NVIDIA/RESET-DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg',
    'Removes the corresponding PowerMizer and P-state values from the installed NVIDIA GPU.', powerMizer, gpu);
const nvidiaPowerOther = x => !powerMizer(x);
const idlePower = x => /^(RMDisableGpuASPMFlags|RmClkPowerOffDramPllWhenUnused|RmMIONoPowerOff|RmOptp2LowerMclk|RmOverrideIdleSlowdownSettings|RMGC6Feature|RMGC6Parameters)$/i.test(x.n);
add('pack-nvidia-idle', 'NVIDIA idle and PCIe power overrides', play, boot, nvidia + 'NVIDIA/DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg',
    'Writes selected driver-specific idle and PCIe power overrides for the installed NVIDIA GPU.', idlePower, gpu);
add('pack-nvidia-reset-extra', 'Remove other NVIDIA driver overrides', play, boot, nvidia + 'NVIDIA/RESET-DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg',
    'Removes the remaining override names listed in the pack reset file.', nvidiaPowerOther, gpu);
const ecc = x => /^(RMAERRForceDisable|RMDisableRCOnDBE|RMAERRHandling)$/i.test(x.n);
const scrub = x => x.n !== 'RMUcodeEncryption';
add('pack-nvidia-ecc', 'NVIDIA error handling overrides', play, boot, nvidia + 'NVIDIA/DISABLE-ECC-AND-ERROR-DETECTION.reg',
    'Writes the pack error handling values for the installed GPU.', ecc, gpu);
add('pack-nvidia-ecc-reset', 'Remove NVIDIA ECC and error overrides', play, boot, nvidia + 'NVIDIA/RESET-DISABLE-ECC-AND-ERROR-DETECTION.reg',
    'Removes all listed ECC and error handling values from the installed NVIDIA GPU.', driver, gpu);
add('pack-nvidia-scrub', 'NVIDIA memory scrubber overrides', play, boot, nvidia + 'NVIDIA/DISABLE-SCRUBBERS.reg',
    'Writes the pack memory scrubber values for the installed NVIDIA GPU.', scrub, gpu);
add('pack-nvidia-scrub-reset', 'Remove NVIDIA scrubber overrides', play, boot, nvidia + 'NVIDIA/RESET-DISABLE-SCRUBBERS.reg',
    'Removes the values listed in the original scrubber reset profile.', driver, gpu);
for (const [id, serviceName, title, detail] of [
  ['pack-service-dps','DPS','Disable Diagnostic Policy Service','Disables startup for the built-in diagnostic service.'],
  ['pack-service-themes','Themes','Disable Themes service','Disables startup for desktop theme support.'],
  ['pack-service-spooler','Spooler','Disable Print Spooler','Disables startup for printing.'],
  ['pack-service-search','WSearch','Disable Windows Search service','Disables startup for Windows Search indexing.'],
  ['pack-service-radio','RmSvc','Disable Radio Management','Disables startup for radio management.'],
  ['pack-service-rdp','SessionEnv','Disable Remote Desktop Configuration','Disables startup for Remote Desktop Configuration.'],
  ['pack-service-gameinput','GameInputSvc','Disable GameInput service','Disables startup for GameInput.'],
]) {
  add(id, title, service, boot, general + 'DISABLE-SERVICES.reg', detail,
      x => x.k.endsWith('\\' + serviceName), '', row => 'serviceTarget(' + row + ')');
}
fs.writeFileSync(new URL('./catalog.inc', import.meta.url), catalog.join('\n') + '\n');
