#include "pack.hpp"
#include "bundle.hpp"
#include "locale.hpp"

#include <objbase.h>
#include <appmodel.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <shellapi.h>

namespace {
struct PackEntry { const wchar_t* file; const wchar_t* state; const wchar_t* english; const wchar_t* russian; };
constexpr PackEntry entries[] = {
#include "pack-index.inc"
};
constexpr PackTool tools[] = {
#include "pack-tools.inc"
};
constexpr PackApp apps[] = {
    {L"Microsoft.Windows.DevHome", L"Windows Advanced Settings", L"Расширенные настройки Windows", L"9N8MHTPHNGVV"},
    {L"Microsoft.PowerAutomateDesktop", L"Power Automate", L"Power Automate", L"9NFTCH6J7FHV"},
    {L"Microsoft.BingNews", L"Microsoft News", L"Новости Microsoft", L"9WZDNCRFHVFW"},
    {L"Microsoft.OutlookForWindows", L"Outlook for Windows", L"Outlook для Windows", L"9NRX63209R7B"},
    {L"Clipchamp.Clipchamp", L"Clipchamp", L"Clipchamp", L"9P1J8S7CCWWT"},
    {L"MicrosoftCorporationII.QuickAssist", L"Quick Assist", L"Быстрая помощь", L"9P7BP5VNWKX5"},
    {L"Microsoft.WindowsCalculator", L"Windows Calculator", L"Калькулятор", L"9WZDNCRFHVN5"},
    {L"Microsoft.WindowsFeedbackHub", L"Feedback Hub", L"Центр отзывов", L"9NBLGGH4R32N"},
    {L"Microsoft.GetHelp", L"Get Help", L"Получение справки", L"9PKDZBMV1H3T"},
    {L"Microsoft.WindowsCamera", L"Windows Camera", L"Камера", L"9WZDNCRFJBBG"},
    {L"Microsoft.YourPhone", L"Phone Link", L"Связь с телефоном", L"9NMPJ99VJBWV"},
    {L"Microsoft.ScreenSketch", L"Snipping Tool", L"Ножницы", L"9MZ95KL8MR0L"},
    {L"Microsoft.MicrosoftStickyNotes", L"Microsoft Sticky Notes", L"Записки", L"9NBLGGH4QGHW"},
    {L"Microsoft.WindowsAlarms", L"Windows Clock", L"Часы", L"9WZDNCRFJ3PR"},
    {L"Microsoft.MicrosoftOfficeHub", L"Microsoft 365 Copilot", L"Microsoft 365 Copilot", L"9WZDNCRD29V9"},
    {L"Microsoft.ZuneMusic", L"Windows Media Player", L"Медиаплеер Windows", L"9WZDNCRFJ3PT"},
    {L"Microsoft.MicrosoftSolitaireCollection", L"Microsoft Solitaire Collection", L"Пасьянсы Microsoft", L"9WZDNCRFHWD2"},
    {L"Microsoft.WindowsSoundRecorder", L"Windows Sound Recorder", L"Звукозапись", L"9WZDNCRFHWKN"},
    {L"Microsoft.BingWeather", L"MSN Weather", L"Погода", L"9WZDNCRFJ3Q2"},
    {L"Microsoft OneDrive", L"Microsoft OneDrive", L"Microsoft OneDrive", L"Microsoft.OneDrive", true},
};
constexpr DWORD appReadMarker = 0x40000000;
constexpr wchar_t oneDriveInstalled[] =
    L"@(Get-ItemProperty -Path 'HKLM:\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*',"
    L"'HKLM:\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*',"
    L"'HKCU:\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\*' -ErrorAction SilentlyContinue | "
    L"Where-Object DisplayName -eq 'Microsoft OneDrive').Count";

bool russian() { return uiLanguage() == Language::Russian; }

Text appInstallerPath() {
    constexpr wchar_t family[] = L"Microsoft.DesktopAppInstaller_8wekyb3d8bbwe";
    UINT32 count = 0, length = 0;
    const auto code = GetPackagesByPackageFamily(family, &count, nullptr, &length, nullptr);
    if (code != ERROR_INSUFFICIENT_BUFFER || !count || !length || count > 128 || length > 65536) return {};
    std::vector<PWSTR> names(count);
    std::vector<wchar_t> buffer(length);
    if (GetPackagesByPackageFamily(family, &count, names.data(), &length, buffer.data())) return {};
    Text result;
    ULONGLONG version = 0;
    for (UINT32 i = 0; i < count; ++i) {
        UINT32 bytes = 0;
        if (PackageIdFromFullName(names[i], 0, &bytes, nullptr) != ERROR_INSUFFICIENT_BUFFER ||
            bytes < sizeof(PACKAGE_ID) || bytes > 65536) continue;
        Bytes identity(bytes);
        if (PackageIdFromFullName(names[i], 0, &bytes, identity.data())) continue;
        const auto& id = *reinterpret_cast<const PACKAGE_ID*>(identity.data());
        if (id.processorArchitecture != PROCESSOR_ARCHITECTURE_AMD64 || id.version.Version < version) continue;
        UINT32 required = 0;
        if (GetPackagePathByFullName(names[i], &required, nullptr) != ERROR_INSUFFICIENT_BUFFER ||
            !required || required > 32768) continue;
        std::vector<wchar_t> location(required);
        if (GetPackagePathByFullName(names[i], &required, location.data())) continue;
        auto path = Text(location.data()) + L"\\winget.exe";
        const auto attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
            continue;
        result = std::move(path);
        version = id.version.Version;
    }
    return result;
}

DWORD startInstaller(const Text& args, HANDLE& process, bool visible) {
    const auto executable = appInstallerPath();
    if (executable.empty()) return ERROR_NOT_FOUND;
    const auto directory = executable.substr(0, executable.find_last_of(L'\\'));
    Text command = L"\"" + executable + L"\" " + args;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION child{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
                        visible ? CREATE_NEW_CONSOLE : CREATE_NO_WINDOW, nullptr, directory.c_str(), &startup, &child))
        return GetLastError();
    CloseHandle(child.hThread);
    process = child.hProcess;
    return ERROR_SUCCESS;
}

Text licenseStatus() {
    struct LicenseStatus {
        GUID sku;
        unsigned status;
        DWORD graceTime;
        DWORD totalGraceDays;
        HRESULT reason;
        uint64_t expiration;
    };
    const auto library = LoadLibraryExW(L"slc.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!library) return {};
    using Open = HRESULT (WINAPI*)(void**);
    using Close = HRESULT (WINAPI*)(void*);
    using Query = HRESULT (WINAPI*)(void*, const GUID*, const GUID*, PCWSTR, UINT*, LicenseStatus**);
    const auto open = reinterpret_cast<Open>(GetProcAddress(library, "SLOpen"));
    const auto close = reinterpret_cast<Close>(GetProcAddress(library, "SLClose"));
    const auto query = reinterpret_cast<Query>(GetProcAddress(library, "SLGetLicensingStatusInformation"));
    const GUID windows{0x55C92734, 0xD682, 0x4D71, {0x98, 0x3E, 0xD6, 0xEC, 0x3F, 0x16, 0x05, 0x9F}};
    Text result;
    void* context = nullptr;
    if (open && close && query && SUCCEEDED(open(&context))) {
        UINT count = 0;
        LicenseStatus* list = nullptr;
        if (SUCCEEDED(query(context, &windows, nullptr, nullptr, &count, &list)) && list) {
            const bool licensed = std::any_of(list, list + count, [](const LicenseStatus& item) { return item.status == 1; });
            result = licensed ? (russian() ? L"Найдена лицензированная редакция Windows." : L"A licensed Windows SKU was found.") :
                                (russian() ? L"API не вернуло лицензированную редакцию Windows." : L"No licensed Windows SKU was returned.");
        }
        if (list) LocalFree(list);
        close(context);
    }
    FreeLibrary(library);
    return result;
}

Text monitorStatus() {
    constexpr GUID monitor{0x4D36E96E, 0xE325, 0x11CE, {0xBF, 0xC1, 0x08, 0x00, 0x2B, 0xE1, 0x03, 0x18}};
    const auto devices = SetupDiGetClassDevsW(&monitor, nullptr, nullptr, DIGCF_PRESENT);
    if (devices == INVALID_HANDLE_VALUE) return {};
    SP_DEVINFO_DATA info{sizeof(info)};
    size_t total = 0, overrides = 0, unreadable = 0;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(devices, i, &info); ++i) {
        ++total;
        const auto root = SetupDiOpenDevRegKey(devices, &info, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (root == INVALID_HANDLE_VALUE) { ++unreadable; continue; }
        HKEY key = nullptr;
        const auto code = RegOpenKeyExW(root, L"EDID_OVERRIDE", 0, KEY_QUERY_VALUE, &key);
        if (!code) {
            DWORD count = 0;
            if (!RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &count,
                                  nullptr, nullptr, nullptr, nullptr) && count) ++overrides;
            RegCloseKey(key);
        } else if (code != ERROR_FILE_NOT_FOUND) { ++unreadable; }
        RegCloseKey(root);
    }
    SetupDiDestroyDeviceInfoList(devices);
    return (russian() ? L"Подключённых мониторов: " : L"Present monitors: ") + std::to_wstring(total) +
           (russian() ? L" / стандартных EDID_OVERRIDE: " : L" / standard EDID overrides: ") + std::to_wstring(overrides) +
           (unreadable ? (russian() ? L" / не прочитано: " : L" / unreadable: ") + std::to_wstring(unreadable) : Text{});
}
}

std::span<const PackTool> packTools() { return tools; }
std::span<const PackApp> packApps() { return apps; }

std::optional<DWORD> readPackApps() {
    static_assert(std::size(apps) < 30);
    Text script = L"$names=@((Appx\\Get-AppxPackage -ErrorAction Stop).Name); $found=0; ";
    for (size_t i = 0; i < std::size(apps); ++i) {
        const auto test = apps[i].traditional ? Text(oneDriveInstalled) : L"$names -contains '" + Text(apps[i].identity) + L"'";
        script += L"if(" + test + L"){$found=$found -bor " +
                  std::to_wstring(1u << i) + L"}; ";
    }
    const auto code = runWindowsPowerShell(script + L"exit (1073741824 -bor $found)", 12000);
    constexpr DWORD mask = (1u << std::size(apps)) - 1;
    if ((code & ~mask) != appReadMarker) return {};
    return code & mask;
}

DWORD removePackApp(size_t index) {
    if (index >= std::size(apps)) return ERROR_INVALID_PARAMETER;
    if (apps[index].traditional) {
        const auto code = runWindowsPowerShell(
            L"if(-not (" + Text(oneDriveInstalled) + L")){exit 0}; "
            L"$dir=[Environment]::GetFolderPath('Windows'); "
            L"$exe=Join-Path $dir 'System32\\OneDriveSetup.exe'; "
            L"if(-not (Test-Path -LiteralPath $exe)){$exe=Join-Path $dir 'SysWOW64\\OneDriveSetup.exe'}; "
            L"if(-not (Test-Path -LiteralPath $exe)){exit 2}; "
            L"$result=Start-Process -FilePath $exe -ArgumentList '/uninstall' -PassThru -Wait; "
            L"if($result.ExitCode){exit $result.ExitCode}; if(" + Text(oneDriveInstalled) + L"){exit 13}; exit 0", 60000);
        return code == 1 ? ERROR_GEN_FAILURE : code;
    }
    const Text app = L"'" + Text(apps[index].identity) + L"'";
    const auto code = runWindowsPowerShell(
        L"$items=@(Appx\\Get-AppxPackage -Name " + app + L" -ErrorAction Stop); "
        L"if($items.NonRemovable -contains $true){exit 5023}; "
        L"foreach($item in $items){Appx\\Remove-AppxPackage -Package $item.PackageFullName -ErrorAction Stop}; "
        L"if(Appx\\Get-AppxPackage -Name " + app + L" -ErrorAction Stop){exit 13}; exit 0", 60000);
    return code == 1 ? ERROR_GEN_FAILURE : code;
}

DWORD startPackAppInstall(size_t index, HANDLE& process) {
    if (index >= std::size(apps)) return ERROR_INVALID_PARAMETER;
    const auto& app = apps[index];
    return startInstaller(L"install --id " + Text(app.installId) + L" --exact --no-upgrade --source " +
                          (app.traditional ? L"winget" : L"msstore"), process, true);
}

bool testPackInstaller() {
    HANDLE process = nullptr;
    if (startInstaller(L"--version", process, false)) return false;
    DWORD code = 1;
    const auto ok = WaitForSingleObject(process, 15000) == WAIT_OBJECT_0 && GetExitCodeProcess(process, &code) && !code;
    CloseHandle(process);
    return ok;
}

Text packSystemStatus() {
    const auto locale = [](const wchar_t* en, const wchar_t* ru) { return russian() ? ru : en; };
    const auto license = licenseStatus();
    Text out = locale(L"Windows Activation: ", L"Активация Windows: ");
    out += license.empty() ? locale(L"Read status in Settings.", L"Состояние доступно в Параметрах.") : license;
    return out + L"\r\n" + monitorStatus();
}

Text packAppStatus(std::optional<DWORD> installedApps) {
    const auto locale = [](const wchar_t* en, const wchar_t* ru) { return russian() ? ru : en; };
    Text out = locale(L"APP STATUS\r\n\r\n", L"СОСТОЯНИЕ ПРИЛОЖЕНИЙ\r\n\r\n");
    for (size_t i = 0; i < std::size(apps); ++i) {
        const auto status = !installedApps ? locale(L"Unknown", L"Не прочитано") :
            *installedApps & (1u << i) ? locale(L"Installed", L"Установлено") : locale(L"Absent", L"Отсутствует");
        out += L"[" + Text(status) + L"] " + locale(apps[i].english, apps[i].russian) + L"\r\n";
    }
    return out;
}

Text packContents() {
    Text out;
    for (const auto& entry : entries) {
        out += L"[" + Text(tr(entry.state)) + L"] " + entry.file + L"\r\n    " +
               (russian() ? entry.russian : entry.english) + L"\r\n";
    }
    return out;
}

bool verifyPackTools() {
    return std::ranges::all_of(tools, [](const PackTool& tool) {
        return tool.files.size() && std::ranges::all_of(tool.files, [](const PackPayload& file) {
            return verifyAsset(static_cast<Asset>(file.resource), file.sha256);
        });
    });
}

DWORD launchBundledPackTool(size_t index, bool verifyOnly) {
    if (index >= std::size(tools)) return ERROR_INVALID_PARAMETER;
    const auto& tool = tools[index];
    AssetDirectory extraction(true);
    Text executable;
    for (const auto& file : tool.files) {
        const auto id = static_cast<Asset>(file.resource);
        if (!verifyAsset(id, file.sha256)) return ERROR_INVALID_DATA;
        const bool entry = Text(file.relative) == tool.executable;
        auto path = extraction.add(id, file.relative, entry);
        if (path.empty()) return ERROR_WRITE_FAULT;
        if (entry) executable = std::move(path);
    }
    if (executable.empty()) return ERROR_FILE_NOT_FOUND;
    if (verifyOnly) return ERROR_SUCCESS;
    const auto directory = executable.substr(0, executable.find_last_of(L'\\'));
    SHELLEXECUTEINFOW request{sizeof(request)};
    request.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    request.lpVerb = L"open";
    request.lpFile = executable.c_str();
    request.lpDirectory = directory.c_str();
    request.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&request)) return GetLastError();
    if (request.hProcess) {
        const auto code = waitForPackProcess(request.hProcess);
        CloseHandle(request.hProcess);
        return code;
    }
    return ERROR_SUCCESS;
}

DWORD openPackUri(HWND owner, const wchar_t* uri) {
    SHELLEXECUTEINFOW request{sizeof(request)};
    request.fMask = SEE_MASK_FLAG_NO_UI;
    request.hwnd = owner;
    request.lpVerb = L"open";
    request.lpFile = uri;
    request.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&request) ? ERROR_SUCCESS : GetLastError();
}

DWORD waitForPackProcess(HANDLE process) {
    if (!process) return ERROR_INVALID_HANDLE;
    if (WaitForSingleObject(process, INFINITE) != WAIT_OBJECT_0) return GetLastError();
    DWORD code = ERROR_GEN_FAILURE;
    return GetExitCodeProcess(process, &code) ? code : GetLastError();
}

bool packSelfTest() {
    const auto executable = systemPath(L"cmd.exe");
    Text command = L"\"" + executable + L"\" /d /c exit 37";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process)) return false;
    CloseHandle(process.hThread);
    const auto code = waitForPackProcess(process.hProcess);
    CloseHandle(process.hProcess);
    return code == 37 && waitForPackProcess(nullptr) == ERROR_INVALID_HANDLE;
}
