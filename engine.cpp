#include <winsock2.h>
#include <ws2tcpip.h>
#include "engine.hpp"
#include "bundle.hpp"
#include "locale.hpp"

#include <bcrypt.h>
#include <cfgmgr32.h>
#include <lm.h>
#include <objbase.h>
#include <powrprof.h>
#include <sddl.h>
#include <setupapi.h>
#include <shellapi.h>
#include <taskschd.h>
#include <winsvc.h>
#include <wbemidl.h>
#include <wtsapi32.h>
#include <iphlpapi.h>
#include <ipifcons.h>
#include <netioapi.h>
#include <array>
#include <cstring>
#include <cwctype>
#include <iomanip>
#include <memory>
#include <sstream>

namespace {
constexpr REGSAM view = KEY_WOW64_64KEY;
constexpr wchar_t pendingPath[] = LR"(Software\WindowsPackTweaker\Pending)";
constexpr wchar_t powerRoot[] = LR"(SYSTEM\CurrentControlSet\Control\Power\User\PowerSchemes\)";
constexpr wchar_t planId[] = L"77b83b41-b1b3-49b8-8ca3-d9476ee27212";
constexpr wchar_t undoPath[] = LR"(SOFTWARE\WindowsPackTweaker\Undo)";
constexpr wchar_t guideScript[] = L"https://github.com/Seniroad/Computer-RU-Setup-guide/blob/ed81d07e2db55cc7ec29bcf4682f6363bd2573e2/files/apply-registry.ps1";
constexpr wchar_t guideMmcss[] = L"https://github.com/Seniroad/Computer-RU-Setup-guide/blob/ed81d07e2db55cc7ec29bcf4682f6363bd2573e2/guide/Windows_Optimization.md#L1071-L1098";

struct Key {
    HKEY handle = nullptr;
    ~Key() { if (handle) RegCloseKey(handle); }
    Key() = default;
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;
};

struct Handle {
    HANDLE handle;
    ~Handle() { if (handle && handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
};

struct Reading {
    DWORD error = ERROR_SUCCESS;
    std::optional<Value> value;
};

Value number(DWORD value) {
    Bytes data(sizeof(value));
    std::memcpy(data.data(), &value, sizeof(value));
    return {REG_DWORD, std::move(data)};
}

Value stringData(const Text& value, DWORD type = REG_SZ) {
    const auto* start = reinterpret_cast<const BYTE*>(value.c_str());
    return {type, Bytes(start, start + (value.size() + 1) * sizeof(wchar_t))};
}

Target dword(HKEY root, Text path, Text name, DWORD value) {
    return {root, std::move(path), std::move(name), number(value)};
}

Target stringValue(HKEY root, Text path, Text name, const Text& value, DWORD type = REG_SZ) {
    return {root, std::move(path), std::move(name), stringData(value, type)};
}

Target binary(HKEY root, Text path, Text name, Bytes value) {
    return {root, std::move(path), std::move(name), Value{REG_BINARY, std::move(value)}};
}

Target absent(HKEY root, Text path, Text name) {
    return {root, std::move(path), std::move(name), {}};
}

Target serviceTarget(Target target) {
    target.service = true;
    target.mustExist = true;
    return target;
}

const wchar_t* offloadProperty(Offload setting) {
    return setting == Offload::ReceiveSegment ? L"ReceiveSegmentCoalescing" : L"PacketCoalescingFilter";
}

Target offloadTarget(Offload setting, DWORD value) {
    auto target = dword(HKEY_LOCAL_MACHINE, L"NetTCPIP", offloadProperty(setting), value);
    target.offload = setting;
    return target;
}

struct WmiThread {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~WmiThread() { if (SUCCEEDED(result)) CoUninitialize(); }
};

struct ComRelease {
    void operator()(IUnknown* object) const { object->Release(); }
};

template<class Interface>
using ComPtr = std::unique_ptr<Interface, ComRelease>;

using BString = std::unique_ptr<wchar_t, decltype(&SysFreeString)>;

Reading readWmiNumber(const wchar_t* nameSpace, const Text& query, const wchar_t* property) {
    const WmiThread thread;
    if (FAILED(thread.result) && thread.result != RPC_E_CHANGED_MODE)
        return {ERROR_NOT_SUPPORTED, {}};
    IWbemLocator* rawLocator = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&rawLocator))))
        return {ERROR_NOT_SUPPORTED, {}};
    const ComPtr<IWbemLocator> locator(rawLocator);
    const BString space(SysAllocString(nameSpace), SysFreeString);
    IWbemServices* rawServices = nullptr;
    if (!space || FAILED(locator->ConnectServer(space.get(), nullptr, nullptr, nullptr, WBEM_FLAG_CONNECT_USE_MAX_WAIT,
                                                  nullptr, nullptr, &rawServices)))
        return {ERROR_NOT_SUPPORTED, {}};
    const ComPtr<IWbemServices> services(rawServices);
    if (FAILED(CoSetProxyBlanket(services.get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                  RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE)))
        return {ERROR_ACCESS_DENIED, {}};
    const BString wql(SysAllocString(L"WQL"), SysFreeString), statement(SysAllocString(query.c_str()), SysFreeString);
    IEnumWbemClassObject* rawRows = nullptr;
    if (!wql || !statement ||
        FAILED(services->ExecQuery(wql.get(), statement.get(), WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                                   nullptr, &rawRows)))
        return {ERROR_NOT_SUPPORTED, {}};
    const ComPtr<IEnumWbemClassObject> rows(rawRows);
    IWbemClassObject* rawItem = nullptr;
    ULONG count = 0;
    if (FAILED(rows->Next(2000, 1, &rawItem, &count)) || count != 1) return {ERROR_NOT_SUPPORTED, {}};
    const ComPtr<IWbemClassObject> item(rawItem);
    VARIANT value;
    VariantInit(&value);
    const auto result = item->Get(property, 0, &value, nullptr, nullptr);
    const bool numeric = value.vt == VT_UI1 || value.vt == VT_I4 || value.vt == VT_UI4;
    const DWORD code = value.vt == VT_UI1 ? value.bVal : value.vt == VT_I4 ?
                       static_cast<DWORD>(value.lVal) : value.ulVal;
    VariantClear(&value);
    return SUCCEEDED(result) && numeric ? Reading{0, number(code)} : Reading{ERROR_INVALID_DATA, {}};
}

std::optional<DWORD> uintValue(const std::optional<Value>& value) {
    if (!value || value->type != REG_DWORD || value->data.size() != sizeof(DWORD)) return {};
    DWORD result = 0;
    std::memcpy(&result, value->data.data(), sizeof(result));
    return result;
}

Reading readOffload(Offload setting) {
    const auto property = offloadProperty(setting);
    auto reading = readWmiNumber(L"ROOT\\StandardCimv2", Text(L"SELECT ") + property +
                                 L" FROM MSFT_NetOffloadGlobalSetting", property);
    if (!reading.error && uintValue(reading.value).value_or(2) > 1) return {ERROR_INVALID_DATA, {}};
    return reading;
}

DWORD runHidden(const Text& executable, const Text& args, DWORD timeout) {
    if (executable.empty()) return ERROR_FILE_NOT_FOUND;
    auto command = L"\"" + executable + L"\" " + args;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &process)) return GetLastError();
    const Handle proc{process.hProcess}, thread{process.hThread};
    const auto status = WaitForSingleObject(proc.handle, timeout);
    if (status != WAIT_OBJECT_0) {
        const auto error = status == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
        if (TerminateProcess(proc.handle, error)) WaitForSingleObject(proc.handle, 2000);
        return error;
    }
    DWORD code = 0;
    if (!GetExitCodeProcess(proc.handle, &code)) return GetLastError();
    return code;
}

DWORD writeOffload(Offload setting, const std::optional<Value>& value) {
    const auto enabled = uintValue(value);
    if (!enabled || *enabled > 1) return ERROR_INVALID_DATA;
    const auto module = systemPath(L"WindowsPowerShell\\v1.0\\Modules\\NetTCPIP\\NetTCPIP.psd1");
    if (module.empty()) return ERROR_FILE_NOT_FOUND;
    Text moduleLiteral;
    for (const auto c : module) {
        moduleLiteral += c;
        if (c == L'\'') moduleLiteral += c;
    }
    return runWindowsPowerShell(L"Import-Module -Name '" + moduleLiteral + L"'; NetTCPIP\\Set-NetOffloadGlobalSetting -" +
                                offloadProperty(setting) + (*enabled ? L" Enabled" : L" Disabled"), 15000);
}

Target nativeTarget(NativeTarget native, Text path, Text name, Value desired) {
    return {HKEY_LOCAL_MACHINE, std::move(path), std::move(name), std::move(desired),
            false, true, true, false, Offload::None, native};
}

Text textOf(const Value& value);

Text systemVolume() {
    wchar_t windows[MAX_PATH]{}, root[MAX_PATH]{};
    if (!GetSystemWindowsDirectoryW(windows, MAX_PATH) || !GetVolumePathNameW(windows, root, MAX_PATH)) return {};
    return root;
}

DWORD taskError(HRESULT error) {
    if (SUCCEEDED(error)) return 0;
    if (HRESULT_FACILITY(error) == FACILITY_WIN32) return HRESULT_CODE(error);
    return static_cast<DWORD>(error);
}

DWORD accessTask(const Target& target, bool* current, std::optional<bool> enabled = {}) {
    const WmiThread com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE) return taskError(com.result);
    ITaskService* rawScheduler = nullptr;
    auto hr = CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&rawScheduler));
    if (FAILED(hr)) return taskError(hr);
    const ComPtr<ITaskService> scheduler(rawScheduler);
    VARIANT empty;
    VariantInit(&empty);
    if (FAILED(hr = scheduler->Connect(empty, empty, empty, empty))) return taskError(hr);
    const BString location(SysAllocString(target.path.c_str()), SysFreeString);
    const BString name(SysAllocString(target.name.c_str()), SysFreeString);
    if (!location || !name) return ERROR_OUTOFMEMORY;
    ITaskFolder* rawFolder = nullptr;
    if (FAILED(hr = scheduler->GetFolder(location.get(), &rawFolder))) return taskError(hr);
    const ComPtr<ITaskFolder> folder(rawFolder);
    IRegisteredTask* rawTask = nullptr;
    if (FAILED(hr = folder->GetTask(name.get(), &rawTask))) return taskError(hr);
    const ComPtr<IRegisteredTask> task(rawTask);
    if (enabled) return taskError(task->put_Enabled(*enabled ? VARIANT_TRUE : VARIANT_FALSE));
    VARIANT_BOOL state = VARIANT_FALSE;
    if (FAILED(hr = task->get_Enabled(&state))) return taskError(hr);
    *current = state != VARIANT_FALSE;
    return 0;
}

Reading readNative(const Target& target) {
    if (target.native == NativeTarget::PasswordAge) {
        USER_MODALS_INFO_0* policy = nullptr;
        const DWORD error = NetUserModalsGet(nullptr, 0, reinterpret_cast<LPBYTE*>(&policy));
        if (error) return {error, {}};
        if (!policy) return {ERROR_INVALID_DATA, {}};
        const auto value = policy->usrmod0_max_passwd_age;
        NetApiBufferFree(policy);
        return {0, number(value)};
    }
    if (target.native == NativeTarget::VolumeLabel) {
        const auto root = systemVolume();
        wchar_t label[MAX_PATH]{};
        if (root.empty()) return {ERROR_NOT_SUPPORTED, {}};
        if (!GetVolumeInformationW(root.c_str(), label, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0))
            return {GetLastError(), {}};
        return {0, stringData(label)};
    }
    if (target.native == NativeTarget::OptionalFeature) {
        const auto state = readWmiNumber(L"ROOT\\CIMV2", L"SELECT InstallState FROM Win32_OptionalFeature "
                                         L"WHERE Name='SearchEngine-Client-Package'", L"InstallState");
        const auto code = uintValue(state.value);
        if (state.error || !code || (*code != 1 && *code != 2)) return {state.error ? state.error : ERROR_NOT_SUPPORTED, {}};
        return {0, number(*code == 1)};
    }
    bool enabled = false;
    const auto error = accessTask(target, &enabled);
    return error ? Reading{error, {}} : Reading{0, number(enabled)};
}

DWORD writeNative(const Target& target, const std::optional<Value>& value) {
    if (target.native == NativeTarget::PasswordAge) {
        const auto age = uintValue(value);
        if (!age) return ERROR_INVALID_DATA;
        USER_MODALS_INFO_1002 policy{*age};
        return NetUserModalsSet(nullptr, 1002, reinterpret_cast<LPBYTE>(&policy), nullptr);
    }
    if (target.native == NativeTarget::VolumeLabel) {
        if (!value || value->type != REG_SZ) return ERROR_INVALID_DATA;
        const auto root = systemVolume();
        if (root.empty()) return ERROR_NOT_SUPPORTED;
        const auto label = textOf(*value);
        return SetVolumeLabelW(root.c_str(), label.c_str()) ? ERROR_SUCCESS : GetLastError();
    }
    const auto enabled = uintValue(value);
    if (!enabled || *enabled > 1) return ERROR_INVALID_DATA;
    if (target.native == NativeTarget::ScheduledTask) return accessTask(target, nullptr, *enabled != 0);
    const auto exitCode = runHidden(systemPath(L"dism.exe"), Text(L"/Online /Quiet /NoRestart ") +
        (*enabled ? L"/Enable-Feature /LimitAccess" : L"/Disable-Feature") +
        L" /FeatureName:SearchEngine-Client-Package", 180000);
    return exitCode == ERROR_SUCCESS_REBOOT_REQUIRED ? ERROR_SUCCESS : exitCode;
}

struct ServiceHandle {
    SC_HANDLE value;
    ~ServiceHandle() { if (value) CloseServiceHandle(value); }
};

ServiceHandle findService(const Target& target, DWORD access, DWORD& error) {
    const ServiceHandle manager{OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT)};
    const auto name = target.path.substr(target.path.find_last_of(L'\\') + 1);
    const auto service = manager.value ? OpenServiceW(manager.value, name.c_str(), access) : nullptr;
    error = service ? ERROR_SUCCESS : GetLastError();
    return ServiceHandle{service};
}

Reading readService(const Target& target) {
    DWORD error = 0;
    const auto service = findService(target, SERVICE_QUERY_CONFIG, error);
    if (!service.value) return {error, {}};
    DWORD bytes = 0;
    QueryServiceConfigW(service.value, nullptr, 0, &bytes);
    if (!bytes || bytes > 65536) return {ERROR_INVALID_DATA, {}};
    Bytes buffer(bytes);
    auto* config = reinterpret_cast<QUERY_SERVICE_CONFIGW*>(buffer.data());
    if (!QueryServiceConfigW(service.value, config, bytes, &bytes)) return {GetLastError(), {}};
    if (!(config->dwServiceType & SERVICE_WIN32)) return {ERROR_NOT_SUPPORTED, {}};
    return {ERROR_SUCCESS, number(config->dwStartType)};
}

bool missing(DWORD code) {
    return code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND;
}

bool presentInstance(Text instance) {
    DEVINST device{};
    return CM_Locate_DevNodeW(&device, instance.data(), CM_LOCATE_DEVNODE_NORMAL) == CR_SUCCESS;
}

Reading read(const Target& target, bool requirePath = false) {
    if (!target.instance.empty() && !presentInstance(target.instance)) return {ERROR_DEVICE_NOT_CONNECTED, {}};
    if (target.native != NativeTarget::None) return readNative(target);
    if (target.service) return readService(target);
    if (target.offload != Offload::None) return readOffload(target.offload);
    Key key;
    DWORD code = RegOpenKeyExW(target.root, target.path.c_str(), 0, KEY_QUERY_VALUE | view, &key.handle);
    if (missing(code) && !requirePath) return {};
    if (code) return {code, {}};
    DWORD type = 0, size = 0;
    code = RegQueryValueExW(key.handle, target.name.c_str(), nullptr, &type, nullptr, &size);
    if (missing(code)) return {};
    if (code) return {code, {}};
    if (size > 1'048'576) return {ERROR_FILE_TOO_LARGE, {}};
    Bytes data(size);
    BYTE dummy = 0;
    code = RegQueryValueExW(key.handle, target.name.c_str(), nullptr, &type,
                            data.empty() ? &dummy : data.data(), &size);
    if (missing(code)) return {};
    if (code) return {code, {}};
    data.resize(size);
    return {ERROR_SUCCESS, Value{type, std::move(data)}};
}

DWORD write(const Target& target, const std::optional<Value>& value) {
    if (!target.instance.empty() && !presentInstance(target.instance)) return ERROR_DEVICE_NOT_CONNECTED;
    if (target.native != NativeTarget::None) return writeNative(target, value);
    if (target.offload != Offload::None) return writeOffload(target.offload, value);
    if (target.service) {
        if (!value || value->type != REG_DWORD || value->data.size() != sizeof(DWORD)) return ERROR_INVALID_DATA;
        DWORD start;
        std::memcpy(&start, value->data.data(), sizeof(start));
        if (start < SERVICE_AUTO_START || start > SERVICE_DISABLED) return ERROR_INVALID_DATA;
        DWORD error = 0;
        const auto service = findService(target, SERVICE_CHANGE_CONFIG, error);
        if (!service.value) return error;
        return ChangeServiceConfigW(service.value, SERVICE_NO_CHANGE, start, SERVICE_NO_CHANGE, nullptr,
                nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) ? ERROR_SUCCESS : GetLastError();
    }
    Key key;
    DWORD code = ERROR_SUCCESS;
    if (value && !target.mustExist) {
        code = RegCreateKeyExW(target.root, target.path.c_str(), 0, nullptr, 0, KEY_SET_VALUE | view,
                               nullptr, &key.handle, nullptr);
    } else {
        code = RegOpenKeyExW(target.root, target.path.c_str(), 0, KEY_SET_VALUE | view, &key.handle);
    }
    if (code) return !value && missing(code) ? ERROR_SUCCESS : code;
    if (value) {
        return RegSetValueExW(key.handle, target.name.c_str(), 0, value->type, value->data.data(),
                              static_cast<DWORD>(value->data.size()));
    }
    code = RegDeleteValueW(key.handle, target.name.c_str());
    return missing(code) ? ERROR_SUCCESS : code;
}

Text textOf(const Value& value) {
    if (value.data.size() % sizeof(wchar_t)) return {};
    Text result(value.data.size() / sizeof(wchar_t), L'\0');
    if (!result.empty()) std::memcpy(result.data(), value.data.data(), value.data.size());
    while (!result.empty() && result.back() == L'\0') result.pop_back();
    return result;
}

Text hex(uint64_t n, int width = 0) {
    std::wostringstream out;
    out << std::hex << std::uppercase << std::setfill(L'0') << std::setw(width) << n;
    return out.str();
}

Text describe(const std::optional<Value>& value) {
    if (!value) return L"not set";
    if (value->type == REG_DWORD && value->data.size() == sizeof(DWORD)) {
        DWORD n;
        std::memcpy(&n, value->data.data(), sizeof(n));
        return L"DWORD " + std::to_wstring(n) + L" (0x" + hex(n) + L")";
    }
    if ((value->type == REG_SZ || value->type == REG_EXPAND_SZ) && value->data.size() % 2 == 0) {
        return Text(value->type == REG_SZ ? L"SZ «" : L"EXPAND_SZ «") + textOf(*value) + L"»";
    }
    Text out = value->type == REG_BINARY ? L"BINARY " : L"type " + std::to_wstring(value->type) + L" ";
    for (size_t i = 0; i < std::min<size_t>(value->data.size(), 64); ++i) {
        if (i) out += L" ";
        out += hex(value->data[i], 2);
    }
    if (value->data.size() > 64) out += L" …";
    return out;
}

Text address(const Target& target) {
    if (target.native == NativeTarget::PasswordAge) return L"Local account policy / Maximum password age (seconds)";
    if (target.native == NativeTarget::VolumeLabel) return systemVolume() + L" / Volume label";
    if (target.native == NativeTarget::ScheduledTask) return L"Task Scheduler / " + target.path + L"\\" + target.name;
    if (target.native == NativeTarget::OptionalFeature) return L"Windows Features / " + target.name;
    if (target.offload != Offload::None) return L"NetTCPIP / " + target.name;
    Text root = target.root == HKEY_CURRENT_USER ? L"HKCU" :
                target.root == HKEY_CLASSES_ROOT ? L"HKCR" : L"HKLM";
    return root + L"\\" + target.path + L"  /  " +
           (target.name.empty() ? L"(Default)" : target.name);
}

Target undoTarget(const Tweak& tweak) {
    const auto sid = userSid();
    const bool machine = requiresAdmin(tweak);
    auto id = tweak.id.starts_with(L"irq-") ? tweak.id.substr(0, tweak.id.find_last_of(L'-')) : tweak.id;
    if (!tweak.deviceId.empty()) id += L"!" + tweak.deviceId;
    return {machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, undoPath, machine ? sid + L"!" + id : id, {}};
}

struct Snapshot { std::optional<Value> before, after; };

Text snapshotAddress(const Tweak& tweak, size_t index) {
    return address(tweak.targets[index]) + (tweak.deviceId.empty() ? Text{} : L"\n" + tweak.deviceId);
}

void appendNumber(Bytes& bytes, DWORD n) {
    const auto value = number(n);
    bytes.insert(bytes.end(), value.data.begin(), value.data.end());
}

void appendValue(Bytes& bytes, const std::optional<Value>& value) {
    appendNumber(bytes, value ? value->type : MAXDWORD);
    appendNumber(bytes, value ? static_cast<DWORD>(value->data.size()) : 0);
    if (value) bytes.insert(bytes.end(), value->data.begin(), value->data.end());
}

std::optional<std::vector<Snapshot>> decodeSnapshot(const Tweak& tweak, const Reading& entry) {
    if (entry.error || !entry.value || entry.value->type != REG_BINARY) return {};
    const auto& bytes = entry.value->data;
    size_t cursor = 0;
    auto takeNumber = [&](DWORD& number) {
        if (bytes.size() - cursor < sizeof(DWORD)) return false;
        std::memcpy(&number, bytes.data() + cursor, sizeof(DWORD));
        cursor += sizeof(DWORD);
        return true;
    };
    auto takeValue = [&](std::optional<Value>& value) {
        DWORD type, size;
        if (!takeNumber(type) || !takeNumber(size) || size > bytes.size() - cursor) return false;
        if (type == MAXDWORD && size) return false;
        if (type != MAXDWORD) value = Value{type, Bytes(bytes.begin() + cursor, bytes.begin() + cursor + size)};
        cursor += size;
        return true;
    };
    DWORD version, count;
    if (!takeNumber(version) || version != 1 || !takeNumber(count) || count != tweak.targets.size()) return {};
    std::vector<Snapshot> result(count);
    for (size_t i = 0; i < count; ++i) {
        std::optional<Value> where;
        if (!takeValue(where) || where != stringData(snapshotAddress(tweak, i)) ||
            !takeValue(result[i].before) || !takeValue(result[i].after)) return {};
    }
    if (cursor != bytes.size()) return {};
    return result;
}

Value encodeSnapshot(const Tweak& tweak, const std::vector<Snapshot>& record) {
    Bytes data;
    appendNumber(data, 1);
    appendNumber(data, static_cast<DWORD>(record.size()));
    for (size_t i = 0; i < record.size(); ++i) {
        appendValue(data, stringData(snapshotAddress(tweak, i)));
        appendValue(data, record[i].before);
        appendValue(data, record[i].after);
    }
    return {REG_BINARY, std::move(data)};
}

struct WriteLock {
    Handle mutex{CreateMutexW(nullptr, FALSE, L"Local\\WindowsPackTweaker-Apply-v1")};
    DWORD status = mutex.handle ? WaitForSingleObject(mutex.handle, 0) : WAIT_FAILED;
    bool held() const { return status == WAIT_OBJECT_0 || status == WAIT_ABANDONED; }
    ~WriteLock() { if (held()) ReleaseMutex(mutex.handle); }
};

Text guidText(const GUID& guid) {
    wchar_t data[40]{};
    if (!StringFromGUID2(guid, data, 40)) return {};
    return Text(data + 1, 36);
}

Text sessionId(Restart restart) {
    // This is the identifier of the current Windows boot, independent of clock adjustments.
    using Query = LONG (NTAPI*)(ULONG, PVOID, ULONG, PULONG);
    static const auto query = reinterpret_cast<Query>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"));
    struct { GUID id; DWORD firmware; ULONGLONG flags; } info{};
    if (!query || query(90, &info, sizeof(info), nullptr) < 0 || IsEqualGUID(info.id, GUID{})) return {};
    Text id = guidText(info.id);
    if (restart == Restart::SignIn) {
        PWSTR raw = nullptr;
        DWORD size = 0;
        if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfo, &raw, &size))
            return {};
        const auto* session = reinterpret_cast<const WTSINFOW*>(raw);
        const auto logon = size >= sizeof(WTSINFOW) ? session->LogonTime.QuadPart : 0;
        WTSFreeMemory(raw);
        if (!logon) return {};
        id += L":" + hex(static_cast<uint64_t>(logon));
    }
    return id;
}

bool isPending(const Tweak& tweak) {
    if (tweak.restart == Restart::None) return false;
    const auto id = sessionId(tweak.restart);
    const Target marker{HKEY_CURRENT_USER, pendingPath, tweak.id, {}};
    const auto state = read(marker);
    return !id.empty() && state.value == stringData(id);
}

bool markPending(const Tweak& tweak) {
    if (tweak.restart == Restart::None) return true;
    const auto id = sessionId(tweak.restart);
    return !id.empty() && write({HKEY_CURRENT_USER, pendingPath, tweak.id, {}}, stringData(id)) == ERROR_SUCCESS;
}

Text liveProbe(const Tweak& tweak, bool& confirmed, bool& waiting) {
    if (tweak.probe == Probe::Mouse) {
        int values[3]{};
        if (!SystemParametersInfoW(SPI_GETMOUSE, 0, values, 0)) return L"Windows SPI_GETMOUSE: " + windowsError(GetLastError());
        const auto matches = [&](size_t target, int actual) {
            const auto& field = tweak.targets[target];
            return !field.enabled || (field.expected && textOf(*field.expected) == std::to_wstring(actual));
        };
        confirmed = matches(0, values[2]) && matches(1, values[0]) && matches(2, values[1]);
        waiting = !confirmed;
        return L"Session acceleration: " + std::to_wstring(values[2]) +
               L", thresholds " + std::to_wstring(values[0]) + L"/" + std::to_wstring(values[1]) + L".";
    }
    if (tweak.probe == Probe::Keyboard) {
        UINT value = 0;
        if (!SystemParametersInfoW(SPI_GETKEYBOARDDELAY, 0, &value, 0))
            return L"Windows SPI_GETKEYBOARDDELAY: " + windowsError(GetLastError());
        const auto& expected = tweak.targets.front().expected;
        if (!expected) return L"Session repeat delay: " + std::to_wstring(value) + L".";
        confirmed = textOf(*expected) == std::to_wstring(value);
        waiting = !confirmed;
        return L"Session repeat delay: " + std::to_wstring(value) + L".";
    }
    if (tweak.probe == Probe::Hover) {
        UINT value = 0;
        if (!SystemParametersInfoW(SPI_GETMOUSEHOVERTIME, 0, &value, 0))
            return L"Windows SPI_GETMOUSEHOVERTIME: " + windowsError(GetLastError());
        const auto& expected = tweak.targets.front().expected;
        if (expected) {
            confirmed = textOf(*expected) == std::to_wstring(value);
            waiting = !confirmed;
        }
        return L"Session hover time: " + std::to_wstring(value) + L" ms.";
    }
    if (tweak.probe == Probe::Mmcss) {
        const auto manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
        if (!manager) return L"Service Control Manager: " + windowsError(GetLastError());
        const auto service = OpenServiceW(manager, L"MMCSS", SERVICE_QUERY_STATUS);
        SERVICE_STATUS status{};
        const bool ok = service && QueryServiceStatus(service, &status);
        const auto error = GetLastError();
        if (service) CloseServiceHandle(service);
        CloseServiceHandle(manager);
        if (!ok) return L"MMCSS status: " + windowsError(error);
        waiting = tweak.id == L"mmcss-off" && status.dwCurrentState != SERVICE_STOPPED;
        confirmed = tweak.id == L"mmcss-off" && status.dwCurrentState == SERVICE_STOPPED;
        if (status.dwCurrentState == SERVICE_STOPPED) return L"MMCSS is stopped.";
        if (status.dwCurrentState == SERVICE_RUNNING) return L"MMCSS is running.";
        return L"MMCSS state code: " + std::to_wstring(status.dwCurrentState) + L".";
    }
    return {};
}

struct PowerSetting { const wchar_t* path; const wchar_t* name; DWORD value; };
constexpr PowerSetting powerSettings[] = {
#include "power.inc"
};

Report checkPlan(const Text& id) {
    size_t matched = 0;
    size_t errors = 0;
    Text differences;
    for (const auto& setting : powerSettings) {
        const auto target = dword(HKEY_LOCAL_MACHINE, powerRoot + id + L"\\" + setting.path, setting.name, setting.value);
        const auto actual = read(target);
        if (!actual.error && actual.value == target.expected) { ++matched; continue; }
        if (actual.error) ++errors;
        differences += Text(setting.path) + L" / " + setting.name + L"\r\n  Target: " + describe(target.expected) +
                       L"   ·   Current: " + (actual.error ? windowsError(actual.error) : describe(actual.value)) + L"\r\n";
    }
    return {errors ? State::Error : matched == std::size(powerSettings) ? State::Match :
            matched ? State::Partial : State::Different,
            L"Matched " + std::to_wstring(matched) + L" / " + std::to_wstring(std::size(powerSettings)) +
            L" AC/DC indices.\r\n\r\n" + differences};
}

std::pair<DWORD, GUID> activePower() {
    GUID* active = nullptr;
    const auto code = PowerGetActiveScheme(nullptr, &active);
    const GUID result = active ? *active : GUID{};
    if (active) LocalFree(active);
    return {code, result};
}

Report inspectPower() {
    const auto [code, active] = activePower();
    if (code) return {State::Error, L"PowerGetActiveScheme: " + windowsError(code)};
    const auto id = guidText(active);
    auto report = checkPlan(id);
    report.detail = L"Active scheme: " + id + L"\r\n\r\n" + report.detail;
    return report;
}

DWORD importPower(const Text& path, const Text& id) {
    const auto exe = systemPath(L"powercfg.exe");
    if (exe.empty()) return ERROR_PATH_NOT_FOUND;
    Text command = L"\"" + exe + L"\" /import \"" + path + L"\" " + id;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &process)) return GetLastError();
    Handle running{process.hProcess}, thread{process.hThread};
    const DWORD wait = WaitForSingleObject(running.handle, 15'000);
    if (wait == WAIT_TIMEOUT) {
        TerminateProcess(running.handle, ERROR_TIMEOUT);
        WaitForSingleObject(running.handle, 2000);
        return ERROR_TIMEOUT;
    }
    if (wait != WAIT_OBJECT_0) return GetLastError();
    DWORD exitCode = 0;
    return GetExitCodeProcess(running.handle, &exitCode) ? exitCode : GetLastError();
}

struct PowerSnapshot { GUID before, after; };
std::optional<PowerSnapshot> decodePowerSnapshot(const Text& text) {
    const auto separator = text.find(L'|');
    const auto before = text.substr(0, separator);
    const auto after = separator == Text::npos ? Text(planId) : text.substr(separator + 1);
    if (before.size() != 36 || after.size() != 36) return {};
    PowerSnapshot record{};
    if (FAILED(CLSIDFromString((L"{" + before + L"}").c_str(), &record.before)) ||
        FAILED(CLSIDFromString((L"{" + after + L"}").c_str(), &record.after))) return {};
    return record;
}

Outcome applyPower(const Tweak& tweak, const Target* batchRecord) {
    auto before = inspect(tweak);
    if (before.complete()) return {std::move(before), L"Already matches."};
    if (before.state == State::Error) return {std::move(before), L"Could not read the active scheme."};
    if (!isAdmin()) return {std::move(before), L"Administrator access required."};
    GUID guid{};
    Text id = planId;
    const Text wrapped = L"{" + id + L"}";
    if (FAILED(CLSIDFromString(wrapped.c_str(), &guid))) return {std::move(before), L"Invalid scheme ID."};
    Key key;
    DWORD code = RegOpenKeyExW(HKEY_LOCAL_MACHINE, (powerRoot + id).c_str(), 0, KEY_QUERY_VALUE | view, &key.handle);
    bool fresh = missing(code);
    if (code && !fresh) return {std::move(before), L"Could not read the scheme: " + windowsError(code)};
    if (!fresh && !checkPlan(id).complete()) {
        // Never delete or overwrite a plan referenced by an older restore point.
        if (FAILED(CoCreateGuid(&guid))) return {std::move(before), L"Could not create a scheme ID."};
        id = guidText(guid);
        fresh = true;
    }
    if (fresh) {
        AssetDirectory extraction;
        const auto path = extraction.add(Asset::Power, L"LLC-CERTIFIED.pow");
        if (path.empty()) return {std::move(before), L"Could not extract the bundled power scheme."};
        code = importPower(path, id);
        if (code) return {std::move(before), L"powercfg import failed: " + std::to_wstring(code)};
    }
    auto imported = checkPlan(id);
    if (!imported.complete()) {
        if (fresh) {
            const auto remove = PowerDeleteScheme(nullptr, &guid);
            if (remove) imported.detail += L"\r\nCould not remove the imported scheme: " + windowsError(remove);
        }
        before.detail += L"\r\nImported scheme:\r\n" + imported.detail;
        return {std::move(before), L"Import did not match the expected indices."};
    }
    const auto [activeError, previous] = activePower();
    if (activeError) return {std::move(before), L"Could not read the previous scheme: " + windowsError(activeError)};
    const auto undo = undoTarget(tweak);
    const auto backup = read(undo);
    if (backup.error) return {std::move(before), L"Could not read the restore point: " + windowsError(backup.error)};
    code = write(undo, stringData(guidText(previous) + L"|" + id));
    if (code) return {std::move(before), L"Could not save the restore point: " + windowsError(code)};
    if (batchRecord) {
        code = write(*batchRecord, stringData(guidText(previous) + L"|" + id));
        if (code) {
            write(undo, backup.value);
            return {std::move(before), L"Could not save batch restore data: " + windowsError(code)};
        }
    }
    code = PowerSetActiveScheme(nullptr, &guid);
    if (code) {
        write(undo, backup.value);
        if (batchRecord) write(*batchRecord, {});
    }
    if (code) return {inspect(tweak), L"Could not activate the scheme: " + windowsError(code)};
    auto result = inspect(tweak);
    const bool matched = result.complete();
    return {std::move(result), matched ? L"Applied. Active scheme and AC/DC indices verified." :
                                        L"Active scheme did not pass readback. A restore point is available."};
}

Text devicePath(const Device& device) {
    return LR"(SYSTEM\CurrentControlSet\Enum\)" + device.id + LR"(\Device Parameters\Interrupt Management\Affinity Policy)";
}

Text deviceProperty(HDEVINFO set, SP_DEVINFO_DATA& item, DWORD property) {
    wchar_t data[512]{};
    if (!SetupDiGetDeviceRegistryPropertyW(set, &item, property, nullptr,
            reinterpret_cast<BYTE*>(data), sizeof(data), nullptr)) return {};
    return data;
}

constexpr wchar_t setupClassPath[] = LR"(SYSTEM\CurrentControlSet\Control\Class\)";
constexpr wchar_t ethernetClass[] = L"{4D36E972-E325-11CE-BFC1-08002BE10318}";
constexpr wchar_t displayClass[] = L"{4D36E968-E325-11CE-BFC1-08002BE10318}";

bool sameText(const Text& a, const Text& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }

bool validDriverKey(const Text& value, const Text& category) {
    return value.size() == category.size() + 5 && sameText(value.substr(0, category.size()), category) &&
           value[category.size()] == L'\\' && value.substr(category.size() + 1).find_first_not_of(L"0123456789") == Text::npos;
}

bool isEthernet(const Text& key) {
    const auto id = read({HKEY_LOCAL_MACHINE, key, L"NetCfgInstanceId", {}});
    if (!id.value || id.value->type != REG_SZ) return false;
    GUID guid{};
    MIB_IF_ROW2 row{};
    return SUCCEEDED(CLSIDFromString(textOf(*id.value).c_str(), &guid)) &&
           ConvertInterfaceGuidToLuid(&guid, &row.InterfaceLuid) == NO_ERROR &&
           GetIfEntry2(&row) == NO_ERROR && row.Type == IF_TYPE_ETHERNET_CSMACD &&
           row.InterfaceAndOperStatusFlags.HardwareInterface;
}

std::vector<DriverDevice> driverBindings(Binding type) {
    const Text category = type == Binding::Ethernet ? ethernetClass : displayClass;
    GUID guid{};
    if (FAILED(CLSIDFromString(category.c_str(), &guid))) return {};
    const auto set = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE) return {};
    std::vector<DriverDevice> result;
    SP_DEVINFO_DATA item{sizeof(item)};
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &item); ++i) {
        wchar_t raw[MAX_DEVICE_ID_LEN]{};
        if (!SetupDiGetDeviceInstanceIdW(set, &item, raw, MAX_DEVICE_ID_LEN, nullptr)) continue;
        Text id = raw;
        Text upper = id;
        std::ranges::transform(upper, upper.begin(), [](wchar_t value) { return static_cast<wchar_t>(towupper(value)); });
        const auto driver = deviceProperty(set, item, SPDRP_DRIVER);
        if (!validDriverKey(driver, category)) continue;
        if (type == Binding::Nvidia) {
            if (!upper.starts_with(L"PCI\\VEN_10DE&") || !sameText(deviceProperty(set, item, SPDRP_SERVICE), L"nvlddmkm"))
                continue;
        } else if ((!upper.starts_with(L"PCI\\") && !upper.starts_with(L"USB\\")) || !isEthernet(setupClassPath + driver)) {
            continue;
        }
        auto name = deviceProperty(set, item, SPDRP_FRIENDLYNAME);
        if (name.empty()) name = deviceProperty(set, item, SPDRP_DEVICEDESC);
        if (name.empty()) name = id;
        result.push_back({std::move(id), driver, std::move(name)});
    }
    SetupDiDestroyDeviceInfoList(set);
    std::ranges::sort(result, {}, &DriverDevice::id);
    return result;
}

std::optional<uint64_t> unsignedText(const Text& input) {
    if (input.empty() || input.size() > 10 || input.find_first_not_of(L"0123456789") != Text::npos) return {};
    uint64_t result = 0;
    for (const auto ch : input) result = result * 10 + (ch - L'0');
    return result;
}

bool advertisedEthernetValue(const Target& target) {
    const auto present = read(target, true);
    if (present.error) return false;
    if (!target.expected) return !present.value || present.value->type == REG_SZ || present.value->type == REG_DWORD;
    if (target.expected->type != REG_SZ || (present.value && present.value->type != REG_SZ)) return false;
    const auto value = textOf(*target.expected);
    const auto descriptor = target.path + L"\\Ndi\\Params\\" + target.name;
    const auto field = [&](const wchar_t* name, const Text& path) {
        auto found = read({HKEY_LOCAL_MACHINE, path, name, {}});
        return found.value && found.value->type == REG_SZ ? textOf(*found.value) : Text{};
    };
    const auto type = field(L"type", descriptor);
    if (type.empty()) return false;
    if (sameText(type, L"enum")) {
        const auto advertised = read({HKEY_LOCAL_MACHINE, descriptor + L"\\enum", value, {}});
        return advertised.value.has_value();
    }
    if (sameText(type, L"int") || sameText(type, L"long") || sameText(type, L"word") || sameText(type, L"dword")) {
        const auto minimum = unsignedText(field(L"min", descriptor));
        const auto maximum = unsignedText(field(L"max", descriptor));
        const auto step = unsignedText(field(L"step", descriptor)).value_or(1);
        const auto desired = unsignedText(value);
        return minimum && maximum && desired && step && *desired >= *minimum && *desired <= *maximum &&
               (*desired - *minimum) % step == 0;
    }
    return field(L"default", descriptor) == value;
}

void bindDriver(Tweak& tweak, const std::vector<DriverDevice>& devices) {
    tweak.deviceId.clear();
    tweak.driverKey.clear();
    tweak.deviceName.clear();
    tweak.bindingIssue.clear();
    for (auto& target : tweak.targets) target.enabled = target.supported = false;
    if (devices.size() != 1) {
        tweak.bindingIssue = devices.empty() ? L"No supported device is present." : L"More than one matching device is present.";
        return;
    }
    tweak.deviceId = devices[0].id;
    tweak.driverKey = devices[0].key;
    tweak.deviceName = devices[0].name;
    for (auto& target : tweak.targets) {
        target.path = setupClassPath + tweak.driverKey;
        target.mustExist = true;
        target.enabled = target.supported = tweak.binding == Binding::Nvidia || advertisedEthernetValue(target);
    }
    if (std::ranges::none_of(tweak.targets, &Target::supported))
        tweak.bindingIssue = L"The driver does not advertise values from this preset.";
}

bool driverStillBound(const Tweak& tweak) {
    if (tweak.binding == Binding::None) return true;
    if (tweak.deviceId.empty() || tweak.driverKey.empty()) return false;
    if (!presentInstance(tweak.deviceId)) return false;
    const auto driver = read({HKEY_LOCAL_MACHINE, LR"(SYSTEM\CurrentControlSet\Enum\)" + tweak.deviceId, L"Driver", {}});
    return driver.value && driver.value->type == REG_SZ && sameText(textOf(*driver.value), tweak.driverKey);
}

std::vector<Target> usbPowerTargets() {
    const auto set = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) return {};
    std::vector<Target> result;
    SP_DEVINFO_DATA item{sizeof(item)};
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &item); ++i) {
        wchar_t raw[MAX_DEVICE_ID_LEN]{};
        if (!SetupDiGetDeviceInstanceIdW(set, &item, raw, MAX_DEVICE_ID_LEN, nullptr)) continue;
        Text instance = raw;
        if (!instance.starts_with(L"USB\\") && !instance.starts_with(L"USBSTOR\\") &&
            !instance.starts_with(L"USBPRINT\\") && !instance.starts_with(L"BTHUSB\\")) continue;
        const auto path = LR"(SYSTEM\CurrentControlSet\Enum\)" + instance + L"\\Device Parameters";
        for (const auto name : {L"EnhancedPowerManagementEnabled", L"SelectiveSuspendEnabled",
                                L"EnableSelectiveSuspend", L"AllowIdleIrpInD3"}) {
            auto target = dword(HKEY_LOCAL_MACHINE, path, name, 0);
            const auto current = read(target, true);
            if (!uintValue(current.value)) continue;
            target.mustExist = true;
            target.instance = instance;
            result.push_back(std::move(target));
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    std::ranges::sort(result, {}, [](const Target& target) { return target.path + L"\n" + target.name; });
    return result;
}
}

const std::vector<Tweak>& catalog() {
    static const auto data = [] {
        std::vector<Tweak> items = {
#include "catalog.inc"
#include "guide.inc"
        {L"power-plan", L"LLC-CERTIFIED power plan", L"System", Restart::None,
         L"TWEAKS/SOFT-RT/TOOLS/LLC-CERTIFIED.pow",
         L"Imports the supplied scheme and checks its AC/DC indices.",
         {}, Probe::Power},
        };
        const auto ethernet = driverBindings(Binding::Ethernet);
        const auto nvidia = driverBindings(Binding::Nvidia);
        for (auto& item : items) {
            if (item.binding == Binding::Ethernet) bindDriver(item, ethernet);
            if (item.binding == Binding::Nvidia) bindDriver(item, nvidia);
            if (item.id == L"pack-usb-power") {
                item.targets = usbPowerTargets();
                if (item.targets.empty()) item.bindingIssue = L"No supported device is present.";
            }
        }
        return items;
    }();
    return data;
}

std::vector<DriverDevice> driverDevices(Binding binding) {
    return binding == Binding::None ? std::vector<DriverDevice>{} : driverBindings(binding);
}

bool bindDriverDevice(Tweak& tweak, const Text& id) {
    if (tweak.binding == Binding::None) return id.empty();
    auto candidates = driverBindings(tweak.binding);
    if (!id.empty()) std::erase_if(candidates, [&](const DriverDevice& device) { return !sameText(device.id, id); });
    bindDriver(tweak, candidates);
    return !tweak.deviceId.empty();
}

static Target driverPreference(Binding binding) {
    return {HKEY_CURRENT_USER, LR"(SOFTWARE\WindowsPackTweaker\Devices)",
            binding == Binding::Ethernet ? L"Ethernet" : L"NVIDIA", {}};
}

Text selectedDriverDevice(Binding binding) {
    const auto stored = read(driverPreference(binding));
    return stored.value && stored.value->type == REG_SZ ? textOf(*stored.value) : Text{};
}

bool selectDriverDevice(Binding binding, const Text& id) {
    return write(driverPreference(binding), id.empty() ? std::nullopt : std::optional{stringData(id)}) == ERROR_SUCCESS;
}

std::vector<Tweak> configuredCatalog() {
    auto result = catalog();
    for (auto& tweak : result) if (tweak.id == L"pack-usb-power") {
        tweak.targets = usbPowerTargets();
        tweak.bindingIssue = tweak.targets.empty() ? L"No supported device is present." : L"";
    }
    for (const auto binding : {Binding::Ethernet, Binding::Nvidia}) {
        auto devices = driverBindings(binding);
        const auto id = selectedDriverDevice(binding);
        if (!id.empty()) std::erase_if(devices, [&](const DriverDevice& device) { return !sameText(device.id, id); });
        for (auto& tweak : result)
            if (tweak.binding == binding) bindDriver(tweak, devices);
    }
    return result;
}

std::optional<Tweak> currentTweak(const Text& id) {
    const auto& all = catalog();
    const auto found = std::ranges::find(all, id, &Tweak::id);
    if (found == all.end()) return {};
    auto tweak = *found;
    if (id == L"pack-usb-power") {
        tweak.targets = usbPowerTargets();
        tweak.bindingIssue = tweak.targets.empty() ? L"No supported device is present." : L"";
    }
    return tweak;
}

Text currentSession(Restart restart) { return sessionId(restart); }

Text statusText(State state) {
    switch (state) {
    case State::Match: return tr(L"Match");
    case State::Partial: return tr(L"Partial");
    case State::Different: return tr(L"Different");
    case State::Pending: return tr(L"Pending");
    case State::SessionDiffers: return tr(L"Session differs");
    case State::Error: return tr(L"Read error");
    case State::Unavailable: return tr(L"Unavailable");
    }
    return {};
}

Text restartText(Restart restart) {
    switch (restart) {
    case Restart::Boot: return tr(L"Restart Windows");
    case Restart::SignIn: return tr(L"Sign out and back in");
    case Restart::None: return tr(L"None");
    }
    return {};
}

Text windowsError(DWORD code) {
    wchar_t* buffer = nullptr;
    Text result = std::to_wstring(code);
    const auto format = [&](LANGID language) {
        return FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                              FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, code, language,
                              reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    };
    if ((uiLanguage() == Language::Russian && format(MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT))) ||
        format(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US))) {
        Text message = buffer;
        LocalFree(buffer);
        while (!message.empty() && iswspace(message.back())) message.pop_back();
        result += L" — " + message;
    }
    return result;
}

Text appPath() {
    wchar_t file[32768]{};
    const DWORD size = GetModuleFileNameW(nullptr, file, 32768);
    if (!size || size >= 32768) return {};
    const Text full(file, size);
    return full.substr(0, full.find_last_of(L'\\'));
}

Text systemPath(const Text& file) {
    wchar_t dir[MAX_PATH]{};
    if (!GetSystemDirectoryW(dir, MAX_PATH)) return {};
    return Text(dir) + L"\\" + file;
}

Text userSid() {
    Handle token{nullptr};
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token.handle)) return {};
    DWORD size = 0;
    GetTokenInformation(token.handle, TokenUser, nullptr, 0, &size);
    Bytes storage(size);
    if (!size || !GetTokenInformation(token.handle, TokenUser, storage.data(), size, &size)) return {};
    const auto* data = reinterpret_cast<const TOKEN_USER*>(storage.data());
    LPWSTR sid = nullptr;
    if (!ConvertSidToStringSidW(data->User.Sid, &sid)) return {};
    Text result = sid;
    LocalFree(sid);
    return result;
}

bool isAdmin() {
    SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    PSID sid = nullptr;
    BOOL admin = FALSE;
    if (AllocateAndInitializeSid(&authority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &sid)) {
        CheckTokenMembership(nullptr, sid, &admin);
        FreeSid(sid);
    }
    return admin;
}

bool sameTarget(const Target& a, const Target& b) {
    return a.root == b.root && _wcsicmp(a.path.c_str(), b.path.c_str()) == 0 &&
           _wcsicmp(a.name.c_str(), b.name.c_str()) == 0;
}

bool hasConflict(const Tweak& a, const Tweak& b) {
    for (const auto& left : a.targets)
        for (const auto& right : b.targets)
            if (left.enabled && right.enabled && sameTarget(left, right) && left.expected != right.expected) return true;
    return false;
}

Text conflictDetails(const Tweak& a, const Tweak& b) {
    Text result;
    for (const auto& left : a.targets) {
        for (const auto& right : b.targets) {
            if (!left.enabled || !right.enabled || !sameTarget(left, right) || left.expected == right.expected) continue;
            result += left.name + L": " + describe(left.expected) + L" / " + describe(right.expected) + L"\r\n";
        }
    }
    return result;
}

namespace {
struct Rule {
    DWORD minimum = 0, maximum = 1;
    std::vector<DWORD> choices;
    std::vector<Text> strings;
    Text limits;
    Text suggested;
    bool removable = false;
};

std::optional<Rule> editRule(const Target& target) {
    const auto& key = target.path;
    const auto& name = target.name;
    if (name == L"Win32PrioritySeparation")
        return Rule{0, 0, {2, 0x14, 0x15, 0x16, 0x18, 0x19, 0x1A, 0x24, 0x25, 0x26, 0x28, 0x29, 0x2A},
                    {}, L"0x02, 0x14-0x16, 0x18-0x1A, 0x24-0x26, 0x28-0x2A", L"0x02 / client baseline"};
    if (name == L"KeyboardDelay")
        return Rule{0, 3, {}, {}, L"0-3 (shortest to longest)", L"1 / short repeat delay"};
    if (name == L"MouseHoverTime")
        return Rule{0, 5000, {}, {}, L"0-5000 ms (editor range)", L"400 ms / avoid accidental hover"};
    if (name == L"MenuShowDelay")
        return Rule{0, 5000, {}, {}, L"0-5000 ms (editor range)", L"200 ms / short menu delay"};
    if (name == L"MouseSpeed" && key == LR"(Control Panel\Mouse)")
        return Rule{0, 2, {}, {}, L"0-2 (acceleration level)", L"0 / linear pointer response"};
    if (name == L"OverlayTestMode")
        return Rule{0, 5, {}, {}, L"0-5 (guide); driver-dependent", L"Remove / system-managed overlay", true};
    if (name == L"RawMouseThrottleDuration")
        return Rule{0, 0, {}, {}, L"Removal only; no validated custom range", L"Remove / system-managed", true};
    if (target.service)
        return Rule{0, 0, {2, 3, 4}, {}, L"2 automatic, 3 manual, 4 disabled", L"Keep current"};
    if (target.offload != Offload::None || target.native == NativeTarget::OptionalFeature ||
        target.native == NativeTarget::ScheduledTask)
        return Rule{0, 1, {}, {}, L"0 off, 1 on", L"Keep current"};
    if (name == L"Start" && key.ends_with(L"\\MMCSS"))
        return Rule{0, 0, {2, 3, 4}, {}, L"2 automatic, 3 manual, 4 disabled", L"2 / automatic multimedia scheduling"};
    if (name == L"Scheduling Category" && key.find(L"\\Multimedia\\SystemProfile\\Tasks\\") != Text::npos)
        return Rule{0, 0, {}, {L"Low", L"Medium", L"High"}, L"Low, Medium, High", L"Medium / preserve audio scheduling"};
    if (name == L"LetAppsRunInBackground")
        return Rule{0, 2, {}, {}, L"0 user control, 1 allow, 2 deny", L"0 / user control", true};
    if (name == L"SystemResponsiveness")
        return Rule{10, 100, {}, {}, L"10-100, in steps of 10", L"20 / reserve capacity for lower-priority work"};
    if (name == L"EnableTransparency" || name == L"AppsUseLightTheme" || name == L"SystemUsesLightTheme")
        return Rule{0, 1, {}, {}, L"0 off, 1 on", L"Keep your preference"};
    if (name == L"HideFileExt" || name == L"HiberbootEnabled" || name == L"AllowClipboardHistory" ||
        name == L"AllowCrossDeviceClipboard" || name == L"DisabledByGroupPolicy" || name == L"AllowOnlineTips" ||
        name == L"DisableSearchBoxSuggestions" || name == L"ShowTaskViewButton" ||
        name == L"ShowRecent" || name == L"ShowFrequent" || name == L"AllowNewsAndInterests")
        return Rule{0, 1, {}, {}, L"0 or 1", name == L"HideFileExt" ? L"0 / show extensions" : L"Keep current",
                    key.find(L"\\Policies\\") != Text::npos};
    if (name == L"Hidden")
        return Rule{1, 2, {}, {}, L"1 show, 2 hide", L"2 / hide by default"};
    return {};
}

Text inputValue(const std::optional<Value>& value) {
    if (!value) return {};
    if (value->type == REG_SZ) return textOf(*value);
    if (value->type == REG_DWORD && value->data.size() == sizeof(DWORD)) {
        DWORD valueData;
        std::memcpy(&valueData, value->data.data(), sizeof(DWORD));
        return std::to_wstring(valueData);
    }
    return {};
}

bool guideMatch(const Target& target) {
    const auto& key = target.path;
    const auto& name = target.name;
    return (key == LR"(Control Panel\Mouse)" &&
            (name == L"MouseSpeed" || name == L"MouseThreshold1" || name == L"MouseThreshold2")) ||
           (key.ends_with(LR"(\StickyKeys)") && name == L"Flags") ||
           name == L"HideFileExt" || name == L"EnableTransparency" || name == L"InsightsEnabled" ||
           name == L"fAllowToGetHelp" || name == L"AllowNewsAndInterests" ||
           name == L"AppCaptureEnabled" || name == L"GameDVR_Enabled" ||
           name == L"GameDVR_DXGIHonorFSEWindowsCompatible" || name == L"GameDVR_FSEBehavior" ||
           name == L"NetworkThrottlingIndex";
}
}

ValueEditor valueEditor(const Tweak& desired, size_t index) {
    if (index >= desired.targets.size()) return {};
    const auto& target = desired.targets[index];
    const Tweak* original = nullptr;
    for (const auto& entry : catalog()) if (entry.id == desired.id) { original = &entry; break; }
    if (!original || index >= original->targets.size()) return {};
    const auto& baseline = original->targets[index];
    ValueEditor editor;
    editor.name = target.name.empty() ? L"(Default)" : target.name;
    editor.address = address(target);
    if (target.supported) {
        const auto current = read(target, target.mustExist);
        editor.current = current.error ? windowsError(current.error) : describe(current.value);
    } else {
        editor.current = L"Unavailable";
    }
    editor.input = inputValue(target.expected);
    const bool fromGuide = original->id.starts_with(L"guide-");
    editor.pack = fromGuide ? L"-" : describe(baseline.expected);
    editor.guide = fromGuide || guideMatch(baseline) ? describe(baseline.expected) : L"-";
    if (fromGuide || !guideMatch(baseline)) {
        for (const auto& row : catalog()) {
            if (row.id.starts_with(L"guide-") == fromGuide) continue;
            for (const auto& other : row.targets) {
                if (!sameTarget(baseline, other)) continue;
                (fromGuide ? editor.pack : editor.guide) = describe(other.expected);
            }
        }
    }
    if (target.name == L"LetAppsRunInBackground")
        editor.pack = L"2 under a different name (trailing space)";
    const auto rule = target.supported ? editRule(baseline) : std::nullopt;
    editor.suggested = rule ? rule->suggested : L"Keep current";
    if (baseline.native == NativeTarget::VolumeLabel) {
        editor.editable = true;
        editor.limits = L"Up to 32 characters on NTFS. Windows validates the label.";
    }
    if (rule) {
        editor.limits = rule->limits;
        editor.removable = rule->removable;
        editor.editable = baseline.name != L"RawMouseThrottleDuration";
    }
    return editor;
}

bool setCustomValue(Tweak& desired, size_t index, const Text& input, bool remove) {
    if (index >= desired.targets.size()) return false;
    auto& target = desired.targets[index];
    const Tweak* original = nullptr;
    for (const auto& entry : catalog()) if (entry.id == desired.id) { original = &entry; break; }
    if (!original || index >= original->targets.size()) return false;
    const auto& baseline = original->targets[index];
    if (!target.supported) return false;
    if (baseline.native == NativeTarget::VolumeLabel) {
        if (remove || input.size() > 32 || input.find_first_of(L"*?/\\|,;:+=[]<>\"") != Text::npos ||
            std::ranges::any_of(input, [](auto ch) { return ch < 32; })) return false;
        target.expected = stringData(input);
        return true;
    }
    const auto rule = editRule(baseline);
    if (!rule || !baseline.expected) return false;
    if (remove) {
        if (!rule->removable) return false;
        target.expected.reset();
        return true;
    }
    if (target.name == L"RawMouseThrottleDuration") return false;
    if (!rule->strings.empty()) {
        const auto choice = std::ranges::find_if(rule->strings, [&](const auto& name) {
            return _wcsicmp(name.c_str(), input.c_str()) == 0;
        });
        if (choice == rule->strings.end()) return false;
        target.expected = stringData(*choice);
        return true;
    }
    auto start = input.find_first_not_of(L" \t");
    const auto last = input.find_last_not_of(L" \t");
    if (start == Text::npos || last - start > 10) return false;
    const bool hexadecimal = input.size() >= start + 2 && input[start] == L'0' &&
                             (input[start + 1] == L'x' || input[start + 1] == L'X');
    if (hexadecimal) start += 2;
    if (start > last) return false;
    uint64_t result = 0;
    for (size_t i = start; i <= last; ++i) {
        const auto ch = towlower(input[i]);
        const int digit = ch >= L'0' && ch <= L'9' ? ch - L'0' :
                          hexadecimal && ch >= L'a' && ch <= L'f' ? ch - L'a' + 10 : -1;
        if (digit < 0) return false;
        result = result * (hexadecimal ? 16 : 10) + digit;
        if (result > MAXDWORD) return false;
    }
    if (rule->choices.empty() ? result < rule->minimum || result > rule->maximum :
        std::ranges::find(rule->choices, result) == rule->choices.end()) return false;
    if (target.name == L"SystemResponsiveness" && result % 10) return false;
    target.expected = baseline.expected->type == REG_SZ ? stringData(std::to_wstring(result)) :
                      number(static_cast<DWORD>(result));
    return true;
}

bool requiresAdmin(const Tweak& tweak) {
    return tweak.probe == Probe::Power || std::ranges::any_of(tweak.targets, [](const Target& target) {
        return target.root != HKEY_CURRENT_USER;
    });
}

DWORD runWindowsPowerShell(const Text& script, DWORD timeout) {
    if (script.find(L'"') != Text::npos) return ERROR_INVALID_PARAMETER;
    return runHidden(systemPath(L"WindowsPowerShell\\v1.0\\powershell.exe"),
                     L"-NoProfile -NonInteractive -Command \"$ErrorActionPreference='Stop'; " + script + L"\"", timeout);
}

DWORD runElevated(const Text& file, const Text& args, const Text& directory) {
    SHELLEXECUTEINFOW request{sizeof(request)};
    request.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
    request.lpVerb = isAdmin() ? L"open" : L"runas";
    request.lpFile = file.c_str();
    request.lpParameters = args.c_str();
    request.lpDirectory = directory.empty() ? nullptr : directory.c_str();
    request.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&request)) return ERROR_SUCCESS;
    return GetLastError();
}

static Text unavailableReason(const Tweak& tweak) {
    if (!tweak.bindingIssue.empty()) return tweak.bindingIssue;
    if (!driverStillBound(tweak)) return L"The device driver changed. Reopen Tweak Grid and review the target.";
    for (const auto& target : tweak.targets) {
        if (!target.enabled || target.native == NativeTarget::None) continue;
        const auto result = readNative(target);
        if (result.error == ERROR_NOT_SUPPORTED || missing(result.error))
            return L"The Windows component is not available on this installation.";
    }
    for (const auto& target : tweak.targets)
        if (target.enabled && target.service && readService(target).error == ERROR_SERVICE_DOES_NOT_EXIST)
            return L"The service is not installed.";
    if (tweak.probe != Probe::Mmcss && tweak.id != L"mmcss-profile" && tweak.id != L"guide-mmcss" &&
        tweak.id != L"guide-mmcss-network") return {};
    const auto service = read({HKEY_LOCAL_MACHINE, LR"(SYSTEM\CurrentControlSet\Services\MMCSS)", L"Start", {}}, true);
    if (missing(service.error) || (!service.error && !service.value)) return L"MMCSS is unavailable on this Windows installation.";
    if (service.error) return L"Could not read MMCSS: " + windowsError(service.error);
    return {};
}

Report inspect(const Tweak& tweak) {
    if (tweak.probe == Probe::Power) return inspectPower();
    if (const auto reason = unavailableReason(tweak); !reason.empty()) return {State::Unavailable, reason};
    size_t matched = 0, errors = 0, total = 0;
    Text detail;
    for (const auto& target : tweak.targets) {
        if (!target.enabled) continue;
        ++total;
        const auto result = read(target, target.mustExist);
        const bool exact = !result.error && result.value == target.expected;
        if (result.error) ++errors;
        if (exact) ++matched;
        detail += (exact ? L"✓ " : L"• ") + address(target) + L"\r\n  Target: " + describe(target.expected) +
                  L"   ·   Current: " + (result.error ? windowsError(result.error) : describe(result.value)) + L"\r\n";
    }
    const bool complete = matched == total;
    bool liveConfirmed = false, liveWaiting = false;
    const auto live = liveProbe(tweak, liveConfirmed, liveWaiting);
    const bool waiting = complete && !liveConfirmed && isPending(tweak);
    const auto state = errors ? State::Error : waiting ? State::Pending : complete && liveWaiting ? State::SessionDiffers :
                       complete ? State::Match : matched ? State::Partial : State::Different;
    Text summary = L"Matched " + std::to_wstring(matched) + L" / " +
                   std::to_wstring(total) + L" values.\r\n";
    if (!live.empty()) summary += live + L"\r\n";
    if (waiting) summary += L"Next: " + restartText(tweak.restart) + L".\r\n";
    if (complete && !waiting && liveWaiting) summary += L"Registry matches. The current session reports a different value.\r\n";
    if (complete && !waiting && !liveConfirmed && !liveWaiting)
        summary += L"Registry values verified. Runtime behavior is unmeasured.\r\n";
    if (!tweak.deviceName.empty()) summary += L"Target device: " + tweak.deviceName + L"\r\n";
    for (const auto& target : tweak.targets)
        if (!target.supported) summary += L"Not advertised by driver: " + target.name + L"\r\n";
    return {state, summary + L"\r\n" + detail};
}

Text currentValues(const Tweak& tweak) {
    Text out;
    if (tweak.probe == Probe::Power) {
        const auto [error, active] = activePower();
        if (error) return windowsError(error);
        const auto id = guidText(active);
        out = L"Active scheme: " + id + L"\r\n";
        for (const auto& setting : powerSettings) {
            const auto target = dword(HKEY_LOCAL_MACHINE, powerRoot + id + L"\\" + setting.path, setting.name, setting.value);
            const auto live = read(target);
            out += address(target) + L" = " + (live.error ? windowsError(live.error) : describe(live.value)) + L"\r\n";
        }
        return out;
    }
    out = tweak.deviceId.empty() ? Text{} : L"Device: " + tweak.deviceId + L"\r\n";
    if (!tweak.bindingIssue.empty()) out += tweak.bindingIssue + L"\r\n";
    for (const auto& target : tweak.targets) {
        if (!target.supported) continue;
        const auto live = read(target, target.mustExist);
        out += address(target) + L" = " + (live.error ? windowsError(live.error) : describe(live.value)) + L"\r\n";
    }
    return out;
}

std::vector<Change> previewChanges(const Tweak& tweak) {
    if (tweak.probe == Probe::Power) {
        const auto report = inspectPower();
        if (report.complete()) return {};
        const auto [code, current] = activePower();
        return {{L"Active power scheme", code ? windowsError(code) : guidText(current),
                 L"LLC-CERTIFIED", code != 0 || report.state == State::Error}};
    }
    if (const auto reason = unavailableReason(tweak); !reason.empty()) return {{tweak.name, reason, L"Skipped", true}};
    std::vector<Change> changes;
    for (const auto& target : tweak.targets) {
        if (!target.enabled) continue;
        const auto reading = read(target, target.mustExist);
        if (reading.error || reading.value != target.expected)
            changes.push_back({address(target), reading.error ? windowsError(reading.error) : describe(reading.value),
                               describe(target.expected), reading.error != 0});
    }
    return changes;
}

static Outcome applyWithRecord(const Tweak& tweak, const Target* batchRecord) {
    const WriteLock lock;
    if (!lock.held())
        return {inspect(tweak), L"Another operation holds the write lock."};
    if (tweak.probe == Probe::Power) return applyPower(tweak, batchRecord);
    auto before = inspect(tweak);
    if (before.complete()) return {std::move(before), L"Already matches."};
    if (before.state == State::Unavailable) return {std::move(before), L"Required component unavailable."};
    if (before.state == State::Error) return {std::move(before), L"Initial read failed."};
    if (requiresAdmin(tweak) && !isAdmin()) return {std::move(before), L"Administrator access required."};

    std::vector<std::optional<Value>> original;
    for (const auto& target : tweak.targets) {
        if (!target.enabled) {
            original.push_back({});
            continue;
        }
        const auto value = read(target, target.mustExist);
        if (value.error) return {inspect(tweak), L"Could not read: " + address(target) + L" · " + windowsError(value.error)};
        original.push_back(value.value);
    }
    const auto undo = undoTarget(tweak);
    const auto previous = read(undo);
    if (previous.error) return {inspect(tweak), L"Could not read the restore point: " + windowsError(previous.error)};
    std::vector<Snapshot> snapshot(tweak.targets.size());
    std::vector<Snapshot> batchSnapshot(tweak.targets.size());
    const auto existing = decodeSnapshot(tweak, previous);
    for (size_t i = 0; i < tweak.targets.size(); ++i) {
        const auto& target = tweak.targets[i];
        if (target.enabled && original[i] != target.expected) snapshot[i] = batchSnapshot[i] = {original[i], target.expected};
        else if (existing) snapshot[i] = (*existing)[i];
    }
    const auto undoError = write(undo, encodeSnapshot(tweak, snapshot));
    if (undoError) return {inspect(tweak), L"Could not save the restore point: " + windowsError(undoError)};
    if (batchRecord) {
        const auto code = write(*batchRecord, encodeSnapshot(tweak, batchSnapshot));
        if (code) {
            write(undo, previous.value);
            return {inspect(tweak), L"Could not save batch restore data: " + windowsError(code)};
        }
    }
    std::vector<size_t> written;
    Text failure;
    for (size_t i = 0; i < tweak.targets.size(); ++i) {
        const auto& target = tweak.targets[i];
        if (!target.enabled) continue;
        if (original[i] == target.expected) continue;
        const auto current = read(target, target.mustExist);
        if (current.error || current.value != original[i]) {
            failure = L"changed before write: " + address(target);
            break;
        }
        const auto code = write(target, target.expected);
        if (code) { failure = address(target) + L" · " + windowsError(code); break; }
        written.push_back(i);
    }
    if (failure.empty() && !inspect(tweak).complete()) failure = L"readback mismatch";
    if (!failure.empty()) {
        Text rollback;
        for (auto it = written.rbegin(); it != written.rend(); ++it) {
            const auto& target = tweak.targets[*it];
            const auto current = read(target, target.mustExist);
            if (!current.error && current.value == original[*it]) continue;
            if (current.error || current.value != target.expected) {
                rollback += L"\r\nChanged outside this operation: " + address(target);
                continue;
            }
            const auto code = write(target, original[*it]);
            const auto restored = read(target, target.mustExist);
            if (code || restored.error || restored.value != original[*it])
                rollback += L"\r\nRestore failed: " + address(target) +
                            L" · " + windowsError(code ? code : restored.error ? restored.error : ERROR_INVALID_DATA);
        }
        if (rollback.empty()) {
            if (batchRecord) write(*batchRecord, {});
            const auto error = write(undo, previous.value);
            if (error) rollback += L"\r\nCould not restore the previous undo record: " + windowsError(error);
        }
        return {inspect(tweak), L"Write failed: " + failure +
                (rollback.empty() && !written.empty() ? L"\r\nPrevious values restored." : rollback)};
    }
    const bool saved = written.empty() || markPending(tweak);
    auto after = inspect(tweak);
    Text message = after.complete() ? L"Applied and verified." : L"Readback failed.";
    if (after.state == State::Pending) message += L" " + restartText(tweak.restart) + L".";
    if (!saved) message += L" Could not save restart state. " + restartText(tweak.restart) + L".";
    return {std::move(after), std::move(message)};
}

Outcome apply(const Tweak& tweak) { return applyWithRecord(tweak, nullptr); }

bool hasRestorePoint(const Tweak& tweak, std::optional<size_t> field) {
    const auto record = read(undoTarget(tweak));
    if (tweak.probe == Probe::Power) return !field && record.value && record.value->type == REG_SZ;
    const auto snapshot = decodeSnapshot(tweak, record);
    if (!snapshot) return false;
    const auto changed = [](const auto& item) { return item.before != item.after; };
    if (field) return *field < snapshot->size() && changed((*snapshot)[*field]);
    return std::ranges::any_of(*snapshot, changed);
}

std::vector<Change> previewRestore(const Tweak& tweak) {
    const auto stored = read(undoTarget(tweak));
    if (stored.error) return {{tweak.name, windowsError(stored.error), {}, true}};
    if (tweak.probe == Probe::Power) {
        const auto saved = stored.value && stored.value->type == REG_SZ ? decodePowerSnapshot(textOf(*stored.value)) : std::nullopt;
        const auto [error, active] = activePower();
        return {{tweak.name, guidText(active), saved ? guidText(saved->before) : L"No valid restore point",
            error != 0 || !saved || (!IsEqualGUID(active, saved->before) && !IsEqualGUID(active, saved->after))}};
    }
    const auto saved = decodeSnapshot(tweak, stored);
    if (!saved) return {{tweak.name, L"Restore point does not match the current target.", {}, true}};
    std::vector<Change> result;
    for (size_t i = 0; i < saved->size(); ++i) {
        const auto& item = (*saved)[i]; if (item.before == item.after) continue;
        const auto live = read(tweak.targets[i], tweak.targets[i].mustExist);
        result.push_back({address(tweak.targets[i]), live.error ? windowsError(live.error) : describe(live.value), describe(item.before),
            live.error || (live.value != item.before && live.value != item.after)});
    }
    return result;
}

static Outcome restoreWithRecord(const Tweak& tweak, std::optional<size_t> field, const Target* batchRecord) {
    const WriteLock lock;
    if (!lock.held()) return {inspect(tweak), L"Another operation holds the write lock."};
    if (requiresAdmin(tweak) && !isAdmin()) return {inspect(tweak), L"Administrator access required."};
    if (!driverStillBound(tweak)) return {inspect(tweak), L"The device driver changed. Reopen Tweak Grid and review the target."};
    const auto where = batchRecord ? *batchRecord : undoTarget(tweak);
    const auto entry = read(where);
    if (entry.error) return {inspect(tweak), L"Could not read the restore point: " + windowsError(entry.error)};
    if (tweak.probe == Probe::Power) {
        if (!entry.value || entry.value->type != REG_SZ) return {inspect(tweak), L"No previous scheme saved."};
        const auto [error, active] = activePower();
        if (error) return {inspect(tweak), L"Could not read the active scheme."};
        const auto saved = decodePowerSnapshot(textOf(*entry.value));
        if (!saved) return {inspect(tweak), L"Invalid stored scheme ID."};
        if (IsEqualGUID(active, saved->before)) {
            const auto code = write(where, {});
            return {inspect(tweak), code ? L"Could not clear the restore point." : L"Restored and verified."};
        }
        if (!IsEqualGUID(active, saved->after))
            return {inspect(tweak), L"The active scheme has changed since Apply."};
        const GUID guid = saved->before;
        const auto code = PowerSetActiveScheme(nullptr, &guid);
        const auto [verifyError, restored] = activePower();
        if (code || verifyError || !IsEqualGUID(guid, restored))
            return {inspect(tweak), L"Could not restore the scheme: " + windowsError(code ? code : verifyError ? verifyError : ERROR_INVALID_DATA)};
        const auto cleanup = write(where, {});
        return {inspect(tweak), cleanup ? L"Restored. Could not clear the restore point." : L"Restored and verified."};
    }

    auto snapshot = decodeSnapshot(tweak, entry);
    if (!snapshot || (field && (*field >= snapshot->size() || (*snapshot)[*field].before == (*snapshot)[*field].after)))
        return {inspect(tweak), L"No restore point."};
    std::vector<size_t> pending;
    for (size_t i = 0; i < tweak.targets.size(); ++i) {
        if (field && *field != i) continue;
        const auto& target = tweak.targets[i];
        const auto& item = (*snapshot)[i];
        if (item.before == item.after) continue;
        const auto current = read(target, target.mustExist);
        if (current.error) return {inspect(tweak), L"Could not read: " + address(target) + L" / " + windowsError(current.error)};
        if (current.value == item.before) continue;
        if (current.value != item.after)
            return {inspect(tweak), L"Changed outside this operation: " + address(target)};
        pending.push_back(i);
    }
    for (const auto i : pending) {
        const auto& target = tweak.targets[i];
        const auto& item = (*snapshot)[i];
        const auto current = read(target, target.mustExist);
        if (current.error || current.value != item.after)
            return {inspect(tweak), L"Changed during restore: " + address(target)};
        const auto code = write(target, item.before);
        const auto confirmed = read(target, target.mustExist);
        if (code || confirmed.error || confirmed.value != item.before)
            return {inspect(tweak), L"Restore failed: " + address(target) + L" / " +
                                    windowsError(code ? code : confirmed.error ? confirmed.error : ERROR_INVALID_DATA)};
    }
    if (field) (*snapshot)[*field] = {};
    const bool remaining = field && std::ranges::any_of(*snapshot, [](const auto& item) { return item.before != item.after; });
    const auto cleanup = write(where, remaining ? std::optional<Value>{encodeSnapshot(tweak, *snapshot)} : std::nullopt);
    if (!pending.empty()) markPending(tweak);
    Text message = cleanup ? L"Restored. Could not clear the restore point." : L"Restored and verified.";
    if (!pending.empty() && tweak.restart != Restart::None) message += L" " + restartText(tweak.restart) + L".";
    return {inspect(tweak), std::move(message)};
}

Outcome restore(const Tweak& tweak, std::optional<size_t> field) {
    return restoreWithRecord(tweak, field, nullptr);
}

namespace {
constexpr wchar_t batchPath[] = LR"(SOFTWARE\WindowsPackTweaker\Batch)";

Target batchTarget(bool machine, const Text& name) {
    return {machine ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, batchPath,
            machine ? userSid() + L"!" + name : name, {}};
}

Target batchEntry(const Batch& batch, const Text& row) {
    return batchTarget(batch.elevated, batch.label + L"!" + row);
}

std::optional<Batch> readBatch(bool machine, const Text& name) {
    const auto value = read(batchTarget(machine, name));
    if (value.error || !value.value || value.value->type != REG_SZ) return {};
    const auto info = textOf(*value.value);
    const auto comma = info.find(L',');
    if (comma != 16 || info.substr(0, comma).find_first_not_of(L"0123456789ABCDEF") != Text::npos) return {};
    Batch batch{info.substr(0, comma), {}, machine};
    size_t start = comma + 1;
    while (start < info.size()) {
        const auto next = info.find(L',', start);
        const auto field = info.substr(start, next == Text::npos ? Text::npos : next - start);
        const auto separator = field.find(L'|');
        const auto row = field.substr(0, separator);
        const auto known = std::ranges::find(catalog(), row, &Tweak::id);
        if (known == catalog().end() || (!machine && requiresAdmin(*known)) ||
            std::ranges::find(batch.rows, row) != batch.rows.end()) return {};
        batch.rows.push_back(row);
        if (separator != Text::npos) batch.deviceIds[row] = field.substr(separator + 1);
        if (next == Text::npos) break;
        start = next + 1;
    }
    return batch;
}

std::optional<Tweak> batchTweak(const Batch& batch, const Text& row) {
    const auto known = std::ranges::find(catalog(), row, &Tweak::id);
    if (known == catalog().end()) return {};
    auto tweak = *known;
    const auto device = batch.deviceIds.find(row);
    if (device != batch.deviceIds.end() && !bindDriverDevice(tweak, device->second)) return {};
    return tweak;
}
}

std::vector<Batch> batchHistory() {
    std::vector<Batch> result;
    for (const bool machine : {false, true}) {
        auto add = [&](const Text& name) {
            auto batch = readBatch(machine, name);
            if (!batch || (name.starts_with(L"Run-") && name.substr(4) != batch->label)) return;
            if (std::ranges::any_of(result, [&](const Batch& other) { return other.label == batch->label; })) return;
            std::erase_if(batch->rows, [&](const Text& row) {
                const auto stored = read(batchEntry(*batch, row));
                return !stored.error && !stored.value;
            });
            if (batch->rows.empty()) {
                batch->restored = read(batchTarget(machine, L"Restored-" + batch->label)).value.has_value();
                if (!batch->restored) return;
            }
            result.push_back(std::move(*batch));
        };
        const auto root = batchTarget(machine, L"");
        Key key;
        if (RegOpenKeyExW(root.root, batchPath, 0, KEY_QUERY_VALUE | view, &key.handle)) continue;
        const Text prefix = machine ? userSid() + L"!" : L"";
        for (DWORD index = 0;; ++index) {
            wchar_t raw[768]{};
            DWORD size = std::size(raw);
            const auto code = RegEnumValueW(key.handle, index, raw, &size, nullptr, nullptr, nullptr, nullptr);
            if (code == ERROR_NO_MORE_ITEMS) break;
            if (code == ERROR_MORE_DATA) continue;
            if (code) break;
            const Text name(raw, size);
            if (name.starts_with(prefix + L"Run-") && name.size() == prefix.size() + 20)
                add(name.substr(prefix.size()));
        }
        add(L"Latest");
    }
    std::ranges::sort(result, std::greater{}, &Batch::label);
    return result;
}

std::optional<Batch> lastBatch() {
    auto history = batchHistory();
    const auto available = std::ranges::find(history, false, &Batch::restored);
    return available == history.end() ? std::nullopt : std::optional(std::move(*available));
}

Text batchDate(const Batch& batch) {
    const auto ticks = std::wcstoull(batch.label.c_str(), nullptr, 16);
    FILETIME file{static_cast<DWORD>(ticks), static_cast<DWORD>(ticks >> 32)}, local{};
    SYSTEMTIME time{};
    if (!FileTimeToLocalFileTime(&file, &local) || !FileTimeToSystemTime(&local, &time)) return batch.label;
    wchar_t display[40]{};
    swprintf(display, std::size(display), L"%04u-%02u-%02u %02u:%02u:%02u", time.wYear, time.wMonth,
             time.wDay, time.wHour, time.wMinute, time.wSecond);
    return display;
}

std::vector<Change> previewBatchUndo(const Batch& batch) {
    std::vector<Change> changes;
    for (auto row = batch.rows.rbegin(); row != batch.rows.rend(); ++row) {
        const auto tweak = batchTweak(batch, *row);
        if (!tweak) { changes.push_back({*row, L"Target device unavailable.", {}, true}); continue; }
        const auto stored = read(batchEntry(batch, *row));
        const auto label = tweakLabel(*tweak);
        if (stored.error) { changes.push_back({label, windowsError(stored.error), {}, true}); continue; }
        if (tweak->probe == Probe::Power) {
            const auto [error, active] = activePower();
            if (!stored.value || stored.value->type != REG_SZ)
                changes.push_back({label, L"No previous scheme saved.", {}, true});
            else {
                const auto saved = decodePowerSnapshot(textOf(*stored.value));
                const auto current = guidText(active);
                changes.push_back({label, error ? windowsError(error) : current,
                    saved ? guidText(saved->before) : L"Invalid stored scheme ID.",
                    error || !saved || (!IsEqualGUID(active, saved->before) && !IsEqualGUID(active, saved->after))});
            }
            continue;
        }
        const auto snapshot = decodeSnapshot(*tweak, stored);
        if (!snapshot) { changes.push_back({label, L"Restore point does not match the current target.", {}, true}); continue; }
        for (size_t i = 0; i < snapshot->size(); ++i) {
            const auto& entry = (*snapshot)[i];
            if (entry.before == entry.after) continue;
            const auto& target = tweak->targets[i];
            const auto live = read(target, target.mustExist);
            changes.push_back({label + L" / " + address(target), live.error ? windowsError(live.error) : describe(live.value),
                               describe(entry.before), live.error || (live.value != entry.before && live.value != entry.after)});
        }
    }
    return changes;
}

std::vector<Outcome> applyBatch(const std::vector<Tweak>& tweaks, Text& error, const WorkProgress& progress) {
    const WriteLock lock;
    if (!lock.held()) { error = L"Another operation holds the write lock."; return {}; }
    for (size_t i = 0; i < tweaks.size(); ++i) {
        for (size_t j = i + 1; j < tweaks.size(); ++j) {
            if (hasConflict(tweaks[i], tweaks[j])) {
                error = tweaks[i].name + L" / " + tweaks[j].name + L"\r\n" + conflictDetails(tweaks[i], tweaks[j]);
                return {};
            }
        }
    }
    FILETIME time{};
    GetSystemTimePreciseAsFileTime(&time);
    const auto ticks = (static_cast<uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    Batch batch{hex(ticks, 16), {}, false};
    for (const auto& tweak : tweaks) {
        const auto report = inspect(tweak);
        if (report.complete() || report.state == State::Error || report.state == State::Unavailable) continue;
        batch.rows.push_back(tweak.id);
        if (!tweak.deviceId.empty()) batch.deviceIds[tweak.id] = tweak.deviceId;
        batch.elevated |= requiresAdmin(tweak);
    }
    if (batch.elevated && !isAdmin()) { error = L"Administrator access required."; return {}; }
    if (!batch.rows.empty()) {
        Text metadata = batch.label;
        for (const auto& row : batch.rows) {
            metadata += L"," + row;
            if (const auto id = batch.deviceIds.find(row); id != batch.deviceIds.end()) metadata += L"|" + id->second;
        }
        const auto code = write(batchTarget(batch.elevated, L"Run-" + batch.label), stringData(metadata));
        if (code) { error = L"Could not create the batch restore point: " + windowsError(code); return {}; }
    }
    std::vector<Outcome> results;
    for (const auto& tweak : tweaks) {
        if (progress && !progress(results.size(), tweaks.size(), tweak.name)) {
            error = L"Cancelled between steps. Remaining tweaks were not applied."; break;
        }
        // A row that changed since the plan was written must be re-previewed.
        const bool planned = std::ranges::find(batch.rows, tweak.id) != batch.rows.end();
        const auto record = batchEntry(batch, tweak.id);
        if (planned) results.push_back(applyWithRecord(tweak, &record));
        else {
            auto report = inspect(tweak);
            const auto message = report.complete() ? L"Already matches." : report.state == State::Unavailable ? L"Required component unavailable." :
                                 report.state == State::Error ? L"Initial read failed." : L"State changed. Run Preview again.";
            results.push_back({std::move(report), message});
        }
    }
    if (progress && results.size() == tweaks.size()) progress(results.size(), tweaks.size(), L"Complete");
    if (!batch.rows.empty()) {
        const bool saved = std::ranges::any_of(batch.rows, [&](const Text& row) { return read(batchEntry(batch, row)).value.has_value(); });
        if (!saved) write(batchTarget(batch.elevated, L"Run-" + batch.label), {});
    }
    return results;
}

std::vector<Outcome> undoBatch(const Text& expected, Text& error, bool historical) {
    const WriteLock lock;
    if (!lock.held()) { error = L"Another operation holds the write lock."; return {}; }
    auto batch = lastBatch();
    if (historical) {
        auto entries = batchHistory();
        const auto selected = std::ranges::find(entries, expected, &Batch::label);
        batch = selected == entries.end() ? std::nullopt : std::optional(*selected);
    }
    if (!batch || batch->restored) { error = L"No batch to undo."; return {}; }
    if (batch->label != expected) { error = L"The last batch changed. Open Undo Batch again."; return {}; }
    if (batch->elevated && !isAdmin()) { error = L"Administrator access required."; return {}; }
    const auto preview = previewBatchUndo(*batch);
    if (std::ranges::any_of(preview, &Change::error)) {
        error = L"Rollback has conflicts. Review History.";
        return {};
    }
    std::vector<Outcome> results;
    for (auto row = batch->rows.rbegin(); row != batch->rows.rend(); ++row) {
        const auto it = batchTweak(*batch, *row);
        if (!it) { error = L"Target device unavailable."; return results; }
        const auto record = batchEntry(*batch, *row);
        auto outcome = restoreWithRecord(*it, {}, &record);
        outcome.message = tweakLabel(*it) + L": " + outcome.message;
        results.push_back(std::move(outcome));
    }
    if (std::ranges::all_of(batch->rows, [&](const Text& row) {
        const auto record = read(batchEntry(*batch, row));
        return !record.error && !record.value;
    })) write(batchTarget(batch->elevated, L"Restored-" + batch->label), stringData(L"1"));
    return results;
}

std::vector<Device> devices(DWORD& error) {
    const auto set = SetupDiGetClassDevsW(nullptr, L"PCI", nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) { error = GetLastError(); return {}; }
    std::vector<Device> result;
    SP_DEVINFO_DATA item{sizeof(item)};
    for (DWORD index = 0; ; ++index) {
        if (!SetupDiEnumDeviceInfo(set, index, &item)) {
            error = GetLastError();
            if (error == ERROR_NO_MORE_ITEMS) error = ERROR_SUCCESS;
            break;
        }
        const auto type = deviceProperty(set, item, SPDRP_CLASS);
        constexpr std::array<const wchar_t*, 5> supported = {L"Display", L"USB", L"SCSIAdapter", L"HDC", L"MEDIA"};
        if (std::ranges::none_of(supported, [&](auto kind) { return _wcsicmp(kind, type.c_str()) == 0; })) continue;
        wchar_t id[MAX_DEVICE_ID_LEN]{};
        if (!SetupDiGetDeviceInstanceIdW(set, &item, id, MAX_DEVICE_ID_LEN, nullptr)) continue;
        auto name = deviceProperty(set, item, SPDRP_FRIENDLYNAME);
        if (name.empty()) name = deviceProperty(set, item, SPDRP_DEVICEDESC);
        if (name.empty()) name = id;
        result.push_back({id, std::move(name), type, deviceProperty(set, item, SPDRP_HARDWAREID),
                          deviceProperty(set, item, SPDRP_LOCATION_PATHS)});
    }
    SetupDiDestroyDeviceInfoList(set);
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.name != b.name ? a.name < b.name : a.id < b.id;
    });
    return result;
}

std::optional<uint64_t> storedIrqMask(const Device& device) {
    const auto path = devicePath(device);
    const auto policy = read(dword(HKEY_LOCAL_MACHINE, path, L"DevicePolicy", 4));
    const auto mask = read(binary(HKEY_LOCAL_MACHINE, path, L"AssignmentSetOverride", {}));
    if (policy.error || mask.error || policy.value != number(4) || !mask.value || mask.value->data.empty() ||
        mask.value->data.size() > sizeof(uint64_t) ||
        (mask.value->type != REG_BINARY && mask.value->type != REG_DWORD && mask.value->type != REG_QWORD)) return {};
    uint64_t value = 0;
    std::memcpy(&value, mask.value->data.data(), mask.value->data.size());
    return value ? std::optional<uint64_t>(value) : std::nullopt;
}

Text cpuTopology() {
    if (GetActiveProcessorGroupCount() != 1) return {};
    DWORD count = 0;
    GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &count);
    if (!count || count > 1'000'000) return {};
    Bytes data(count);
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore,
            reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(data.data()), &count)) return {};
    std::vector<std::pair<uint64_t, BYTE>> cores;
    for (size_t offset = 0; offset < count;) {
        const auto* entry = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(data.data() + offset);
        if (count - offset < sizeof(LOGICAL_PROCESSOR_RELATIONSHIP) + sizeof(DWORD) ||
            entry->Relationship != RelationProcessorCore || entry->Size > count - offset ||
            entry->Size < offsetof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX, Processor.GroupMask) + sizeof(GROUP_AFFINITY) ||
            entry->Processor.GroupCount != 1 || entry->Processor.GroupMask[0].Group != 0) return {};
        cores.push_back({entry->Processor.GroupMask[0].Mask, entry->Processor.EfficiencyClass});
        offset += entry->Size;
    }
    if (cores.empty()) return {};
    const auto cpu = read({HKEY_LOCAL_MACHINE, LR"(HARDWARE\DESCRIPTION\System\CentralProcessor\0)", L"ProcessorNameString", {}});
    if (!cpu.value || cpu.value->type != REG_SZ || textOf(*cpu.value).empty()) return {};
    std::sort(cores.begin(), cores.end());
    Text out = textOf(*cpu.value) + L" / " + std::to_wstring(GetActiveProcessorCount(0));
    for (const auto& [mask, efficiency] : cores) out += L" / " + hex(mask) + L":" + std::to_wstring(efficiency);
    return out;
}

Text deviceSummary(const Device& device) {
    const auto path = devicePath(device);
    const auto policy = read(dword(HKEY_LOCAL_MACHINE, path, L"DevicePolicy", 4));
    const auto mask = read(binary(HKEY_LOCAL_MACHINE, path, L"AssignmentSetOverride", {}));
    if (policy.error || mask.error) return L"Error " + std::to_wstring(policy.error ? policy.error : mask.error);
    if (!policy.value && !mask.value) return L"Default";
    uint64_t value = 0;
    if (mask.value && !mask.value->data.empty() && mask.value->data.size() <= 8 &&
        (mask.value->type == REG_BINARY || mask.value->type == REG_DWORD || mask.value->type == REG_QWORD)) {
        std::memcpy(&value, mask.value->data.data(), mask.value->data.size());
    }
    if (policy.value == number(4) && value) {
        const auto pending = isPending(irqTweak(device, value));
        return (pending ? L"Restart pending / CPU " : L"CPU ") + processorList(value);
    }
    return L"Other policy";
}

std::optional<uint64_t> parseProcessors(const Text& input, DWORD active) {
    if (!active || active > 64 || input.empty()) return {};
    uint64_t mask = 0;
    size_t start = 0;
    for (;;) {
        const auto next = input.find(L',', start);
        const auto token = input.substr(start, next == Text::npos ? Text::npos : next - start);
        const auto first = token.find_first_not_of(L" \t");
        const auto last = token.find_last_not_of(L" \t");
        if (first == Text::npos || last - first > 1) return {};
        unsigned cpu = 0;
        for (size_t i = first; i <= last; ++i) {
            if (token[i] < L'0' || token[i] > L'9') return {};
            cpu = cpu * 10 + (token[i] - L'0');
        }
        if (cpu >= active) return {};
        mask |= uint64_t{1} << cpu;
        if (next == Text::npos) break;
        start = next + 1;
    }
    return mask;
}

Text processorList(uint64_t mask) {
    Text list;
    for (unsigned i = 0; i < 64; ++i) {
        if (!(mask & (uint64_t{1} << i))) continue;
        if (!list.empty()) list += L", ";
        list += std::to_wstring(i);
    }
    return list;
}

Tweak irqTweak(const Device& device, uint64_t mask) {
    const auto path = devicePath(device);
    Bytes bytes(sizeof(mask));
    std::memcpy(bytes.data(), &mask, sizeof(mask));
    auto assignment = binary(HKEY_LOCAL_MACHINE, path, L"AssignmentSetOverride", std::move(bytes));
    auto policy = dword(HKEY_LOCAL_MACHINE, path, L"DevicePolicy", 4);
    return {L"irq-" + device.id + L"-" + hex(mask, 16), device.name, L"IRQ Affinity", Restart::Boot,
            device.id, L"Logical CPUs " + processorList(mask) + L". Mask 0x" + hex(mask, 16) + L".",
            {std::move(assignment), std::move(policy)}};
}

bool selfTest() {
    const auto legacyPower = decodePowerSnapshot(planId);
    const Text alternate = L"381b4222-f694-41f0-9685-ff5bb260df2e";
    const auto newPower = decodePowerSnapshot(Text(planId) + L"|" + alternate);
    if (!legacyPower || !newPower || !IsEqualGUID(legacyPower->before, legacyPower->after) ||
        IsEqualGUID(newPower->before, newPower->after) || decodePowerSnapshot(L"invalid") ||
        decodePowerSnapshot(Text(planId) + L"|broken")) return false;
    if (!parseProcessors(L"0, 32, 63", 64) || *parseProcessors(L"0, 32, 63", 64) != 0x8000000100000001ull ||
        parseProcessors(L"2,", 3) || parseProcessors(L"3", 3) || parseProcessors(L"0", 65) ||
        processorList(0x8000000100000001ull) != L"0, 32, 63") return false;
    if (sessionId(Restart::Boot).empty() || sessionId(Restart::SignIn).empty()) return false;
    const auto& items = catalog();
    const auto quantum = std::ranges::find(items, L"priority-separation", &Tweak::id);
    const auto guide = std::ranges::find(items, L"guide-quantum", &Tweak::id);
    if (quantum == items.end() || guide != items.end() || quantum->targets.size() != 1 ||
        quantum->targets[0].expected != dword(HKEY_LOCAL_MACHINE, L"", L"", 0x18).expected) return false;
    auto custom = *quantum;
    if (setCustomValue(custom, 0, L"0xFF", false) || setCustomValue(custom, 0, L"0x18;", false) ||
        !setCustomValue(custom, 0, L"0x02", false) || !hasConflict(custom, *quantum)) return false;
    const auto offload = std::ranges::find(items, L"pack-net-offload", &Tweak::id);
    const auto spooler = std::ranges::find(items, L"pack-service-spooler", &Tweak::id);
    if (offload == items.end() || spooler == items.end()) return false;
    auto netChoice = *offload;
    auto serviceChoice = *spooler;
    if (setCustomValue(netChoice, 0, L"2", false) || setCustomValue(netChoice, 0, L"", true) ||
        !setCustomValue(netChoice, 0, L"0", false) || !hasConflict(*offload, netChoice) ||
        setCustomValue(serviceChoice, 0, L"0", false) || setCustomValue(serviceChoice, 0, L"", true) ||
        !setCustomValue(serviceChoice, 0, L"3", false) || !hasConflict(*spooler, serviceChoice)) return false;
    const Text key = LR"(Software\WindowsPackTweakerTest-)" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                     std::to_wstring(GetTickCount64());
    const Target a = dword(HKEY_CURRENT_USER, key, L"Number", 17);
    const Target b = stringValue(HKEY_CURRENT_USER, key, L"Text", L"test value");
    const Target c = binary(HKEY_CURRENT_USER, key, L"Binary", {1, 2, 3});
    const Tweak test{key, L"Test", L"", Restart::None, L"", L"", {a, b, c}};
    const Tweak conflict{L"conflict", L"Test", L"", Restart::None, L"", L"",
                         {dword(HKEY_CURRENT_USER, key, L"number", 18)}};
    const auto incorrect = stringValue(HKEY_CURRENT_USER, key, L"Number", L"17");
    const auto outside = stringData(L"external change");
    bool passed = hasConflict(test, conflict) && inspect(test).state == State::Different &&
        write(incorrect, incorrect.expected) == ERROR_SUCCESS && write(b, b.expected) == ERROR_SUCCESS &&
        inspect(test).state == State::Partial && apply(test).report.state == State::Match &&
        hasRestorePoint(test) && apply(test).message.starts_with(L"Already") &&
        write(a, outside) == ERROR_SUCCESS && restore(test).message.starts_with(L"Changed outside") &&
        read(c).value == c.expected && write(a, a.expected) == ERROR_SUCCESS &&
        restore(test).message.starts_with(L"Restored") && !hasRestorePoint(test) &&
        read(a).value == incorrect.expected && !read(c).value;
    auto removeOnly = test;
    removeOnly.targets[0].enabled = false;
    removeOnly.targets[1].expected.reset();
    removeOnly.targets[2].enabled = false;
    passed = passed && apply(removeOnly).report.complete() && !read(b).value &&
             read(a).value == incorrect.expected && restore(removeOnly).message.starts_with(L"Restored") &&
             read(b).value == b.expected && !hasRestorePoint(removeOnly);
    passed = passed && apply(test).report.complete() && hasRestorePoint(test, 0) && hasRestorePoint(test, 2) &&
             restore(test, 0).message.starts_with(L"Restored") && !hasRestorePoint(test, 0) &&
             read(c).value == c.expected && hasRestorePoint(test, 2) &&
             restore(test, 2).message.starts_with(L"Restored") && !hasRestorePoint(test);
    const Target simulatedBatch{HKEY_CURRENT_USER, key, L"BatchSnapshot", {}};
    passed = passed && previewChanges(test).size() == 2 &&
             applyWithRecord(test, &simulatedBatch).report.complete() &&
             write(a, outside) == ERROR_SUCCESS &&
             restoreWithRecord(test, {}, &simulatedBatch).message.starts_with(L"Changed outside") &&
             read(c).value == c.expected && write(a, a.expected) == ERROR_SUCCESS &&
             restoreWithRecord(test, {}, &simulatedBatch).message.starts_with(L"Restored") &&
             !read(simulatedBatch).value && read(a).value == incorrect.expected && !read(c).value;
    auto alternateExpected = test;
    alternateExpected.targets[0].expected = number(999);
    passed = passed && currentValues(test) == currentValues(alternateExpected);
    const auto unchanged = read(a).value;
    Text cancelError;
    size_t callbacks = 0;
    const auto cancelled = applyBatch({test}, cancelError, [&](size_t done, size_t total, const Text&) {
        ++callbacks; return done != 0 || total != 1;
    });
    passed = passed && cancelled.empty() && callbacks == 1 && cancelError.starts_with(L"Cancelled") && read(a).value == unchanged;
    const auto cleanup = write(undoTarget(test), {});
    passed = RegDeleteKeyExW(HKEY_CURRENT_USER, key.c_str(), view, 0) == ERROR_SUCCESS && !cleanup && passed;

    const auto mouse = std::ranges::find(items, L"mouse-accel", &Tweak::id);
    if (mouse == items.end()) return false;
    FILETIME clock{};
    GetSystemTimePreciseAsFileTime(&clock);
    const auto ticks = (static_cast<uint64_t>(clock.dwHighDateTime) << 32) | clock.dwLowDateTime;
    const Batch fixture{hex(ticks, 16), {mouse->id}, false};
    const auto metadata = batchTarget(false, L"Run-" + fixture.label);
    const auto archive = batchTarget(false, L"Restored-" + fixture.label);
    const auto record = batchEntry(fixture, mouse->id);
    std::vector<Snapshot> values;
    for (const auto& target : mouse->targets) {
        const auto live = read(target);
        if (live.error) return false;
        values.push_back({live.value, stringData(L"history-test-preset-" + fixture.label)});
    }
    const auto lookup = [&]() -> std::optional<Batch> {
        const auto history = batchHistory();
        const auto match = std::ranges::find(history, fixture.label, &Batch::label);
        return match == history.end() ? std::nullopt : std::optional(*match);
    };
    bool historyPassed = !write(metadata, stringData(fixture.label + L"," + mouse->id)) &&
                         !write(record, encodeSnapshot(*mouse, values));
    const auto saved = lookup();
    const auto preview = saved ? previewBatchUndo(*saved) : std::vector<Change>{};
    historyPassed = historyPassed && saved && !saved->restored && !preview.empty() &&
                    std::ranges::none_of(preview, &Change::error);
    values.front().before = stringData(L"history-test-original-" + fixture.label);
    if (write(record, encodeSnapshot(*mouse, values))) historyPassed = false;
    const auto conflicting = previewBatchUndo(fixture);
    historyPassed = historyPassed && std::ranges::any_of(conflicting, &Change::error);
    Text blocked;
    const auto undo = undoBatch(fixture.label, blocked, true);
    historyPassed = historyPassed && undo.empty() && blocked.starts_with(L"Rollback has conflicts");
    if (write(record, {}) || write(archive, stringData(L"1"))) historyPassed = false;
    const auto archived = lookup();
    historyPassed = historyPassed && archived && archived->restored && archived->rows.empty();
    const auto cleanRecord = write(record, {});
    const auto cleanMetadata = write(metadata, {});
    const auto cleanArchive = write(archive, {});
    return passed && historyPassed && !cleanRecord && !cleanMetadata && !cleanArchive;
}
