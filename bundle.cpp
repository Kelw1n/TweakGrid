#include "bundle.hpp"
#include <objbase.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <sddl.h>

namespace {
constexpr wchar_t scriptName[] = L"BYND-TOOL.exe";
constexpr wchar_t scriptHash[] = L"C8915CD79763BC739072956407069E72B20D2D439876DE509D4000DFC3CB7F2A";
constexpr wchar_t pciHash[] = L"8C58EE7625BF4EE2B2431994C179FEE66CBD44E06D07BFDC9F1F17BA9186D320";
constexpr wchar_t powerHash[] = L"D9476EE272128A01593819A40AD2CDCD54DF1916ED6A45A1BB919E2243FC1388";

bool digestMatches(std::span<const BYTE> data, const wchar_t* expected) {
    if (data.empty()) return false;
    BYTE digest[32]{};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(data.data()),
                   static_cast<ULONG>(data.size()), digest, sizeof(digest)) != 0) return false;
    constexpr wchar_t digits[] = L"0123456789ABCDEF";
    for (size_t i = 0; i < sizeof(digest); ++i) {
        if (expected[i * 2] != digits[digest[i] >> 4] || expected[i * 2 + 1] != digits[digest[i] & 15])
            return false;
    }
    return true;
}
}

std::span<const BYTE> asset(Asset id) {
    const auto exe = GetModuleHandleW(nullptr);
    const auto resource = FindResourceW(exe, MAKEINTRESOURCEW(static_cast<WORD>(id)), RT_RCDATA);
    if (!resource) return {};
    const auto loaded = LoadResource(exe, resource);
    const auto* data = static_cast<const BYTE*>(loaded ? LockResource(loaded) : nullptr);
    return data ? std::span<const BYTE>(data, SizeofResource(exe, resource)) : std::span<const BYTE>{};
}

bool verifyAsset(Asset id, const wchar_t* expected) {
    return digestMatches(asset(id), expected);
}

bool verifyAssets() {
    return digestMatches(asset(Asset::Device), scriptHash) && digestMatches(asset(Asset::Pci), pciHash) &&
           digestMatches(asset(Asset::Power), powerHash) &&
           digestMatches(asset(Asset::CpMono), L"0AFE6DFCD891B6D5E9651EA515CD834393F1BD2CDE7073F13F064DFB31F70554") &&
           digestMatches(asset(Asset::Relicus), L"FB59B33AD9F9D538E5B92FD2C70A4A4567D8F42DBD22B3485971049CA90BC30D") &&
           !asset(Asset::FontLicense).empty() && !asset(Asset::GuideLicense).empty() &&
           digestMatches(asset(Asset::Cru), L"6BD53F11C51BAB8FD438478BFA8A757BF8C4950C0FC23CCEE385083030F126EF") &&
           digestMatches(asset(Asset::CruReset), L"70639C195430AFB92799D711ED784406BFDFD04C648D5F3E4D9873DA0063660B") &&
           digestMatches(asset(Asset::CruRestart), L"B68EE265308DC9DA7DBB521BB71238D27AC50A5EE816F21C13818393BE982D7A") &&
           digestMatches(asset(Asset::CruRestart64), L"5F779BB822AEDAF5BD11693CDF73F6C7C3342F37371A78C07C2ACA1E15DBFD00") &&
           digestMatches(asset(Asset::CruLicense), L"6FE5AFBC865931CB73AD7245F0FF6C96A5781F8C19BF086074E6BF604C040FF9");
}

AssetDirectory::AssetDirectory(bool allowStandardUser) {
    PWSTR raw = nullptr;
    const bool elevated = isAdmin();
    if (!elevated && !allowStandardUser) return;
    const auto& location = elevated ? FOLDERID_ProgramData : FOLDERID_LocalAppData;
    if (FAILED(SHGetKnownFolderPath(location, 0, nullptr, &raw))) return;
    Text base(raw);
    CoTaskMemFree(raw);
    GUID id{};
    wchar_t name[40]{};
    if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, name, 40)) return;
    const Text directory = base + L"\\RelicTuner-" + name;
    PSECURITY_DESCRIPTOR access = nullptr;
    Text descriptor = L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)";
    if (!elevated) {
        const auto sid = userSid();
        if (sid.empty()) return;
        descriptor += L"(A;OICI;FA;;;" + sid + L")";
    }
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(descriptor.c_str(),
            SDDL_REVISION_1, &access, nullptr)) return;
    SECURITY_ATTRIBUTES security{sizeof(security), access, FALSE};
    const auto created = CreateDirectoryW(directory.c_str(), &security);
    LocalFree(access);
    if (!created) return;
    directoryHandle_ = CreateFileW(directory.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (directoryHandle_ == INVALID_HANDLE_VALUE) {
        RemoveDirectoryW(directory.c_str());
        return;
    }
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(directoryHandle_, &info) || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
        CloseHandle(directoryHandle_);
        directoryHandle_ = INVALID_HANDLE_VALUE;
        return;
    }
    directory_ = directory;
}

AssetDirectory::~AssetDirectory() {
    for (const auto& [path, handle] : files_) {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
        DeleteFileW(path.c_str());
    }
    for (auto it = folders_.rbegin(); it != folders_.rend(); ++it) RemoveDirectoryW(it->c_str());
    if (directoryHandle_ != INVALID_HANDLE_VALUE) CloseHandle(directoryHandle_);
    if (!directory_.empty()) RemoveDirectoryW(directory_.c_str());
}

Text AssetDirectory::add(Asset id, const wchar_t* name, bool lock) {
    const auto bytes = asset(id);
    if (directory_.empty() || bytes.empty()) return {};
    const Text relative = name;
    Text file = directory_;
    size_t start = 0;
    while (start < relative.size()) {
        const auto separator = relative.find_first_of(L"\\/", start);
        const auto part = relative.substr(start, separator == Text::npos ? separator : separator - start);
        if (part.empty() || part == L"." || part == L".." || part.find(L':') != Text::npos) return {};
        file += L"\\" + part;
        if (separator == Text::npos) break;
        if (CreateDirectoryW(file.c_str(), nullptr)) folders_.push_back(file);
        else if (std::ranges::find(folders_, file) == folders_.end()) return {};
        start = separator + 1;
        if (start == relative.size()) return {};
    }
    auto handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) return {};
    DWORD count = 0;
    const bool written = WriteFile(handle, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) &&
                         count == bytes.size();
    CloseHandle(handle);
    handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                         OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE) { DeleteFileW(file.c_str()); return {}; }
    files_.push_back({file, handle});
    LARGE_INTEGER size{};
    if (!written || !GetFileSizeEx(handle, &size) || size.QuadPart != static_cast<LONGLONG>(bytes.size())) return {};
    BYTE actual[64 * 1024];
    for (size_t offset = 0; offset < bytes.size();) {
        const auto length = static_cast<DWORD>(std::min(sizeof(actual), bytes.size() - offset));
        if (!ReadFile(handle, actual, length, &count, nullptr) || count != length ||
            !std::ranges::equal(std::span(actual, count), bytes.subspan(offset, count))) return {};
        offset += count;
    }
    if (!lock) {
        CloseHandle(handle);
        files_.back().second = INVALID_HANDLE_VALUE;
    }
    return file;
}

DWORD launchBundledDevice() {
    if (!isAdmin()) return ERROR_ELEVATION_REQUIRED;
    if (!verifyAssets()) return ERROR_INVALID_DATA;
    AssetDirectory extraction;
    const auto script = extraction.add(Asset::Device, scriptName);
    if (script.empty() || extraction.add(Asset::Pci, L"pci.ids").empty()) return ERROR_WRITE_FAULT;
    PWSTR documents = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_CREATE, nullptr, &documents))) return ERROR_PATH_NOT_FOUND;
    Text directory = Text(documents) + L"\\TweakGrid"; CoTaskMemFree(documents);
    if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return GetLastError();
    directory += L"\\BYND";
    if (!CreateDirectoryW(directory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return GetLastError();
    const auto saved = directory + L"\\device_settings_backup.json";
    const auto local = extraction.path() + L"\\device_settings_backup.json";
    Text command = L"\"" + script + L"\"";
    STARTUPINFOW startup{sizeof(startup)}; PROCESS_INFORMATION process{};
    if (!CreateProcessW(script.c_str(), command.data(), nullptr, nullptr, FALSE, 0,
                        nullptr, directory.c_str(), &startup, &process)) return GetLastError();
    CloseHandle(process.hThread);
    DWORD code = ERROR_GEN_FAILURE;
    if (WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0) GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    WIN32_FILE_ATTRIBUTE_DATA moduleData{}, savedData{};
    if (GetFileAttributesExW(local.c_str(), GetFileExInfoStandard, &moduleData)) {
        const bool present = GetFileAttributesExW(saved.c_str(), GetFileExInfoStandard, &savedData);
        if (!present || CompareFileTime(&moduleData.ftLastWriteTime, &savedData.ftLastWriteTime) >= 0) {
            const auto temporary = saved + L".tmp";
            if (!CopyFileW(local.c_str(), temporary.c_str(), FALSE)) return GetLastError();
            if (!MoveFileExW(temporary.c_str(), saved.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return GetLastError();
        }
        DeleteFileW(local.c_str());
    }
    return code;
}

DWORD launchBundledCru(CruAction action) {
    if (!isAdmin()) return ERROR_ELEVATION_REQUIRED;
    if (!verifyAssets()) return ERROR_INVALID_DATA;
    AssetDirectory extraction;
    const auto editor = extraction.add(Asset::Cru, L"CRU.exe");
    const auto reset = extraction.add(Asset::CruReset, L"reset-all.exe");
    const auto restart = extraction.add(Asset::CruRestart64, L"restart64.exe");
    if (editor.empty() || reset.empty() || restart.empty() ||
        extraction.add(Asset::CruRestart, L"restart.exe").empty() ||
        extraction.add(Asset::CruLicense, L"Info.txt").empty()) return ERROR_WRITE_FAULT;
    const auto& file = action == CruAction::Reset ? reset : action == CruAction::Restart ? restart : editor;
    Text command = L"\"" + file + L"\"";
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(file.c_str(), command.data(), nullptr, nullptr, FALSE, 0,
                        nullptr, extraction.path().c_str(), &startup, &process)) return GetLastError();
    CloseHandle(process.hThread);
    const auto waited = WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    if (waited != WAIT_OBJECT_0 || !GetExitCodeProcess(process.hProcess, &code)) code = GetLastError();
    CloseHandle(process.hProcess);
    return code;
}
