import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';

const root = process.argv[2] ?? 'D:/WINDOWS';
const general = 'TWEAKS/GENERAL/';
const network = 'TWEAKS/NETWOKR-ADAPTER/';
const gpu = 'DRIVERS/NVIDIA-GPU-DRIVER/';
const cru = general + 'CRU/';
const txt = (name, body) => fs.writeFileSync(new URL(name, import.meta.url), body);
const wide = s => 'L' + JSON.stringify(s);
const byFile = new Map();
const toolEntries = [];
const resources = [];
const payloads = new Map();
const payloadDir = new URL('./Assets/PackPayloads/', import.meta.url);
fs.mkdirSync(payloadDir, {recursive:true});
const coverage = (name, kind, en, ru) => byFile.set(name.toLowerCase(), {name, kind, en, ru});
function folder(prefix, kind, en, ru) {
  byFile.set((prefix + '*').toLowerCase(), {name:prefix + '*', kind, en, ru});
}
function payload(source, relative) {
  const data = fs.readFileSync(path.join(root,source));
  const hash = createHash('sha256').update(data).digest('hex').toUpperCase();
  if (!payloads.has(hash)) {
    const id = 2000 + payloads.size;
    payloads.set(hash,id);
    fs.writeFileSync(new URL(id + '.bin',payloadDir),data);
    resources.push(id + ' RCDATA "Assets/PackPayloads/' + id + '.bin"');
  }
  return '{' + [payloads.get(hash),wide(relative),wide(hash)].join(', ') + '}';
}
function tool(name, en, ru, installer = false, companions = [], base = path.posix.dirname(name)) {
  const executable = path.posix.relative(base,name);
  const files = [name,...companions].map(source=>payload(source,path.posix.relative(base,source)));
  toolEntries.push('    {' + [name,en,ru,executable].map(wide).join(', ') + ', ' + installer + ', {\n        ' +
    files.join(',\n        ') + '\n    }},');
  coverage(name, 'Embedded', 'Runs from the executable after checking the embedded file hashes.', 'Запускается из EXE после сверки хешей встроенных файлов.');
  for (const companion of companions)
    coverage(companion, 'Embedded', 'Extracted beside its bundled utility when needed.', 'Извлекается рядом со встроенной утилитой при запуске.');
}
function companions(base, match) {
  return allFiles(base).filter(match).sort();
}

tool('APPS/7ZIP/7z2301-x64.exe','7-Zip installer','Установщик 7-Zip',true);
tool('APPS/AUTORUNS/Autoruns.exe','Autoruns','Autoruns');
tool('APPS/D3DREG/d3dreg.exe','D3DReg','D3DReg');
tool('APPS/DeviceCleanup/DeviceCleanup.exe','Device Cleanup','Device Cleanup');
tool('APPS/GenericLogViewer/GenericLogViewer.exe','Generic Log Viewer','Generic Log Viewer',false,
  companions('APPS/GenericLogViewer',name=>!/\.exe$/i.test(name)));
tool('APPS/HWiNFO64/HWiNFO64.exe','HWiNFO64','HWiNFO64');
tool('APPS/LLG-MODDED NVIDIA INSPECTOR/nvidiaProfileInspector.exe','LLG NVIDIA Profile Inspector','LLG NVIDIA Profile Inspector',false,
  companions('APPS/LLG-MODDED NVIDIA INSPECTOR',name=>/\.(xml|nip|txt)$/i.test(name)));
tool('APPS/QueryDisplayScaling/QueryDisplayScaling.exe','Query Display Scaling','Query Display Scaling');
tool('APPS/USBTREEVIEW/UsbTreeView.exe','USB Device Tree Viewer','USB Device Tree Viewer');
tool(gpu+'Nvidia Profile Inspector/nvidiaProfileInspector.exe','NVIDIA Profile Inspector (V4)','NVIDIA Profile Inspector (V4)',false,
  companions(gpu+'Nvidia Profile Inspector',name=>/\.(xml|nip)$/i.test(name)));
tool(gpu+'NVCleanstall_1.19.0.exe','NVCleanstall','NVCleanstall');
const ddu = gpu+'Display Driver Uninstaller';
tool(ddu+'/Display Driver Uninstaller.exe','Display Driver Uninstaller','Display Driver Uninstaller',true,
  companions(ddu,name=>/\.(cfg|xml|txt)$/i.test(name) && !/DDU Logs|\/Settings\/Settings\.xml/i.test(name)));
tool('DRIVERS/NETWORK/REALTEK-NETADAPTERCX-Без-Энергосбережениия/Install_PCIE_Win11_11028_20_DMAROFF_01262026.exe','Realtek Ethernet driver','Драйвер Realtek Ethernet',true);
tool(general+'5. Установка-Chrome.exe','Chrome installer','Установщик Chrome',true);
tool(general+'6. Установка-7-Zip.exe','Pack 7-Zip installer','Установщик 7-Zip из пака',true);
tool('TWEAKS/SOFT-RT/TOOLS/POWER-SCHEME-MANAGER/POWER-SCHEME-MANAGER.exe','Power Scheme Manager','Power Scheme Manager');
tool('APPS/hidusbf/DRIVER/Setup.exe','HIDUSBF Setup','Настройка HIDUSBF',true,
  companions('APPS/hidusbf',name=>/\.(sys|inf|cat|cer|txt|cmd)$/i.test(name) || name.endsWith('/sx64.exe')),'APPS/hidusbf');

folder(cru, 'Embedded', 'CRU and its display restart/reset utilities are built in.', 'CRU и команды перезапуска и сброса дисплея встроены.');
folder('APPS/CRU/', 'Duplicate', 'The newer CRU copy in TWEAKS is bundled.', 'В сборку включена более новая копия из TWEAKS.');
folder(general + 'UPDATE WINDOWS/', 'Reference', 'Third-party policy and protection changes require separate review.', 'Сторонние изменения защиты и политик требуют отдельной проверки.');
folder('TWEAKS/SOFT-RT/IMOD/', 'Reference', 'Hardware USB register tools are device-specific.', 'Средства записи аппаратных регистров USB зависят от контроллера.');
folder('APPS/hidusbf/DRIVER/', 'Dependency', 'HIDUSBF companion driver files travel with the original folder.', 'Файлы драйвера HIDUSBF используются из папки оригинала.');
folder(gpu + 'Nvidia Profile Inspector/', 'Profile', 'Open NVIDIA Profile Inspector to inspect or import the preset.', 'Пресет просматривается и импортируется в NVIDIA Profile Inspector.');
folder('APPS/LLG-MODDED NVIDIA INSPECTOR/', 'Profile', 'Open the LLG NVIDIA Profile Inspector to inspect or import the preset.', 'Пресет просматривается и импортируется в LLG NVIDIA Profile Inspector.');
folder(gpu + 'Display Driver Uninstaller/', 'Dependency', 'The original DDU folder supplies its own assets.', 'Вспомогательные файлы используются из папки DDU.');
coverage(general+'1. Активация-Windows.BAT','Windows Settings','Activation opens Windows Settings for a product key or digital license. The original BAT fetches and runs a third-party script and is catalogued by name.','Активация открывает параметры Windows для ключа или цифровой лицензии. Оригинальный BAT загружает и выполняет сторонний скрипт и отмечен в каталоге по имени.');
coverage(general+'2 uac-securitywarn.bat','Reference','UAC and security-warning settings. Review the impact of the original script separately.','UAC и предупреждения безопасности. Последствия исходного BAT проверяются отдельно.');
coverage(general+'3 one-drive.bat','Partial','OneDrive can be checked and removed independently in PACK. Edge Update and recursive shortcut deletion are not run.','В PACK доступны проверка и удаление OneDrive. Удаление Edge Update и поиск с удалением ярлыков по всему диску не запускаются.');
coverage(general+'6 base.bat','Integrated','The GUI separates the base registry profile into independently checked tweaks.','Базовый профиль реестра разбит на отдельные проверяемые твики.');
coverage(general+'4.1 uwp-apps-w11.bat','Partial','Individual AppX removal and verified status for the current user are in PACK. Background-app settings are in Tweaks.','В PACK доступны проверка и удаление 19 приложений AppX по одному для текущего пользователя. Фоновые параметры доступны в твиках.');
coverage(general+'9. windows-personalization-w11.bat','Partial','Explorer, theme, OEM, volume label and local password age are in Tweaks. BCD description and desktop namespace deletions remain reference only.','Проводник, тема, OEM, метка тома и срок локальных паролей доступны в твиках. Название загрузки BCD и удаление разделов пространства имён рабочего стола остаются в описи.');
coverage(general+'Disable Disk Indexing.bat','Integrated','Reads the image feature state and changes it through DISM, with verification and rollback.','Проверяет компонент образа, меняет через DISM и поддерживает откат.');
coverage(general+'Disable Scheduled Tasks.bat','Partial','Seven tasks from the pack backup have individually verified and reversible controls. Other tasks can be reviewed in Task Scheduler.','Семь задач из бэкапа проверяются и переключаются по отдельности с откатом. Остальные доступны для просмотра в Планировщике задач.');
coverage(general+'Disable-All-Device-PowerSaving.bat','Partial','USB device registry values already present can be changed and restored. Bulk wake and network power actions remain reference only.','Можно изменить и восстановить существующие параметры USB-устройств. Массовое изменение пробуждения и питания сети остаётся в описи.');
coverage(general+'DISABLE-SERVICES.reg','Partial','Selected optional services have typed startup and rollback entries in Tweaks. Other service and driver entries are for review.','Для отдельных необязательных служб доступны проверка, запись и откат. Остальные службы и драйверы указаны для проверки.');
coverage(general+'DISABLE-SMARTSCREEN.bat','Reference','Attempts to rename a Windows security component.','Пытается переименовать системный компонент SmartScreen.');
coverage(general+'Take-Ownership/InstallTakeOwnership.reg','Reference','Adds a broad ownership and permissions context-menu command.','Добавляет контекстную команду смены владельца и разрешений.');
coverage(general+'3. Отключение-Уведомлений.url','Windows Settings','Notifications button opens the same Windows Settings page.','Кнопка уведомлений открывает ту же страницу параметров Windows.');
coverage(general+'8. Удаление-Ненужных-Программ.lnk','Windows Settings','Installed Apps opens the Windows app management page.','Кнопка приложений открывает управление приложениями Windows.');
coverage(network+'DISABLE-POWERSAVING.reg','Partial','The Network power profile can use values advertised by one identifiable Ethernet driver.','Твик питания сети учитывает значения, объявленные драйвером однозначно определённого Ethernet-адаптера.');
coverage(network+'OPTIMIZE-NETWORKING.reg','Partial','Supported Ethernet properties and selected global NDIS values are in Tweaks.','Доступны свойства драйвера Ethernet и часть глобальных значений NDIS.');
coverage(network+'FIX-LINK-SPEED.reg','Integrated','Removes matching optional link overrides on the identified Ethernet adapter.','Удаляет соответствующие переопределения согласования линка у определённого Ethernet-адаптера.');
coverage(network+'NETWORK-TWEAKS.ps1','Integrated','The two global TCP/IP settings from the script are applied through Windows and verified with readback.','Два глобальных параметра TCP/IP из скрипта применяются через Windows и сверяются обратным чтением.');
coverage(network+'CHECK-POWER-MANAGEMENT.ps1','Reference','Read-only PowerShell report of adapter power management capabilities and settings.','Скрипт PowerShell читает возможности и параметры управления питанием адаптеров.');
coverage(network+'find_network_adapter_path.bat','Partial','The Tweaks tab discovers the matching driver key independently of the original adapter slot.','Приложение самостоятельно определяет ключ драйвера, независимо от номера адаптера в исходном паке.');
coverage(gpu+'Nvidia Profile Inspector/DisableDynamicPstate.reg','Integrated','Binds the registry value to one identifiable NVIDIA GPU instead of writing every display slot.','Привязывает параметр к определённой NVIDIA вместо записи во все слоты видеокарт.');
coverage(gpu+'NVIDIA/DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg','Partial','PowerMizer, P-state and selected idle fields are in Tweaks. Watchdog, thermal and other low-level overrides remain reference only.','Доступны PowerMizer, P-state и часть настроек простоя. Watchdog, тепловые и другие низкоуровневые значения остаются в описи.');
coverage(gpu+'NVIDIA/RESET-DISABLE-POWERSAVING+OPTIMIZE-NVIDIA-DRIVER.reg','Integrated','Two reset entries cover all value names listed in the original reset file.','Два твика сброса покрывают все имена из файла сброса.');
coverage(gpu+'NVIDIA/DISABLE-ECC-AND-ERROR-DETECTION.reg','Partial','Three error-reporting overrides are offered for an identified NVIDIA GPU.','Доступны три переопределения обработки ошибок для определённой NVIDIA.');
coverage(gpu+'NVIDIA/RESET-DISABLE-ECC-AND-ERROR-DETECTION.reg','Integrated','Removes all listed ECC override values for the identified GPU.','Удаляет перечисленные переопределения ECC для определённой NVIDIA.');
coverage(gpu+'NVIDIA/DISABLE-SCRUBBERS.reg','Partial','Memory scrubber overrides are offered independently. The microcode-encryption value remains reference only.','Настройки проверки памяти доступны отдельно. Значение шифрования микрокода осталось в описи.');
coverage(gpu+'NVIDIA/RESET-DISABLE-SCRUBBERS.reg','Integrated','Removes all listed scrubber reset values for the identified GPU.','Удаляет все значения из файла сброса проверки памяти для определённой NVIDIA.');

const generated = fs.readFileSync(new URL('catalog.inc',import.meta.url),'utf8');
for (const m of generated.matchAll(/Restart::\w+, L("(?:\\.|[^"\\])*"), /g)) {
  const name = JSON.parse(m[1]);
  if (!byFile.has(name.toLowerCase())) coverage(name,'Integrated','Has verified entries in Tweaks.','Есть записи с проверкой в разделе твиков.');
}
coverage('TWEAKS/SOFT-RT/TOOLS/LLC-CERTIFIED.pow','Embedded','Bundled power scheme with activation and rollback in Tweaks.','Встроенная схема питания с применением и откатом.');
for(const name of ['DEVICE-TWEAKER-UPDATE-2026-LLG-X-LLC-UPDATED.ps1','RUN-DEVICE-TWEAKER.bat','pci.ids'])
  coverage('TWEAKS/SOFT-RT/TOOLS/'+name,'Embedded','The original Device Tweaker is bundled.','Оригинальный Device Tweaker встроен.');

function allFiles(dir) {
  const files = [];
  for (const item of fs.readdirSync(path.join(root,dir),{withFileTypes:true})) {
    const name = dir ? dir + '/' + item.name : item.name;
    if (item.isDirectory()) files.push(...allFiles(name));
    else if (item.isFile()) files.push(name);
  }
  return files;
}
const defaults = {kind:'Reference', en:'Present in the source pack. Review the source or its parent utility.',ru:'Есть в исходном паке. Проверьте сам файл или связанную утилиту.'};
const aux = {kind:'Dependency', en:'Data, documentation, log or companion file kept with the original.',ru:'Данные, документация, журнал или вспомогательный файл остаются в исходной папке.'};
const files = allFiles('').sort();
const inApp = /\.(reg|bat|ps1|exe|nip|pow|cmd|url|lnk)$/i;
const compiled = [];
const report = ['TWEAK GRID 0.6 — СОСТАВ ПАКА', '', 'Обнаружено файлов: ' + files.length,
  'Embedded — встроено. Integrated — проверяемый твик. Partial — перенесена часть.', 
  'Reference — файл указан для проверки. Profile — пресет для ручного импорта.', '',
];
for (const name of files) {
  const key = name.toLowerCase();
  const match = byFile.get(key) ?? Array.from(byFile).find(([pattern]) => pattern.endsWith('/*') && key.startsWith(pattern.slice(0,-1)))?.[1]
      ?? (inApp.test(name) ? defaults : aux);
  report.push('[' + match.kind + '] ' + name, '    ' + match.ru);
  if (inApp.test(name)) compiled.push('    {' + [name,match.kind,match.en,match.ru].map(wide).join(', ') + '},');
}
txt('pack-index.inc', compiled.join('\n') + '\n');
txt('pack-tools.inc', toolEntries.join('\n') + '\n');
txt('pack-payloads.rc', resources.join('\n') + '\n');
if (process.argv[3]) fs.writeFileSync(process.argv[3],report.join('\r\n')+'\r\n','utf8');
