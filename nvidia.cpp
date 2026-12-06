#include "nvidia.hpp"
#include "locale.hpp"

#include <array>
#include <cstring>
#include <iomanip>
#include <memory>
#include <sstream>
#include <variant>

namespace {
using SettingValue = std::variant<uint32_t, Text>;
struct PresetSetting { uint32_t id; const wchar_t* name; SettingValue value; };
const PresetSetting preset[] = {
#include "nvidia-v4.inc"
};
constexpr size_t count = std::size(preset);
static_assert(count < 64);
constexpr wchar_t backupKey[] = LR"(SOFTWARE\WindowsPackTweaker\NvidiaV4)";
constexpr wchar_t backupName[] = L"LLC-OPTIMIZED-V4";
constexpr uint32_t backupVersion = 1;
constexpr auto settingNotFound = -160;
constexpr uint32_t dword = 0, wideString = 3, currentProfile = 0;
constexpr size_t stringLimit = 2048;

// NVDRS_SETTING_V1 layout and entry points from NVIDIA's public NVAPI headers.
#pragma pack(push, 4)
union NvValue {
    uint32_t number;
    wchar_t string[stringLimit];
    BYTE binary[4100];
};
struct NvSetting {
    uint32_t version;
    wchar_t name[stringLimit];
    uint32_t id, type, location, currentPredefined, predefinedValid;
    NvValue predefined, current;
};
#pragma pack(pop)
static_assert(sizeof(NvSetting) == 12320 && offsetof(NvSetting, current) == 8220);
constexpr uint32_t settingVersion = sizeof(NvSetting) | (1u << 16);

Text translate(const wchar_t* en, const wchar_t* ru) {
    return uiLanguage() == Language::Russian ? ru : en;
}

Text identifier(uint32_t id) {
    std::wostringstream output;
    output << L"0x" << std::uppercase << std::hex << std::setw(8) << std::setfill(L'0') << id;
    return output.str();
}

Text displayValue(const SettingValue& value) {
    if (const auto n = std::get_if<uint32_t>(&value)) return identifier(*n);
    return std::get<Text>(value);
}

struct Driver {
    using Initialize = int (__cdecl*)();
    using Query = void* (__cdecl*)(uint32_t);
    using Session = int (__cdecl*)(void*);
    using Profile = int (__cdecl*)(void*, void**);
    using Read = int (__cdecl*)(void*, void*, uint32_t, NvSetting*);
    using Set = int (__cdecl*)(void*, void*, NvSetting*);
    using Delete = int (__cdecl*)(void*, void*, uint32_t);
    using ErrorText = int (__cdecl*)(int, char*);
    using Enumerate = int (__cdecl*)(void**, uint32_t*);

    HMODULE library = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    Query query = library ? reinterpret_cast<Query>(GetProcAddress(library, "nvapi_QueryInterface")) : nullptr;
    Initialize unload = nullptr;
    Session destroy = nullptr, save = nullptr;
    Read read = nullptr;
    Set set = nullptr;
    Delete remove = nullptr;
    ErrorText errorText = nullptr;
    void* session = nullptr;
    void* base = nullptr;
    Text error;

    template<class Function> Function api(uint32_t id) const { return reinterpret_cast<Function>(query(id)); }

    Driver() {
        error = translate(L"NVIDIA driver or GPU unavailable.", L"Драйвер или видеокарта NVIDIA недоступны.");
        if (!query) return;
        const auto initialize = api<Initialize>(0x0150e828);
        const auto exit = api<Initialize>(0xd22bdd7e);
        const auto enumerate = api<Enumerate>(0xe5ac921f);
        const auto create = api<int (__cdecl*)(void**)>(0x0694d52e);
        destroy = api<Session>(0xdad9cff8);
        const auto load = api<Session>(0x375dbd6b);
        save = api<Session>(0xfcbc7e14);
        const auto getBase = api<Profile>(0xda8466a0);
        read = api<Read>(0x73bf8338);
        set = api<Set>(0x577dd202);
        remove = api<Delete>(0xe4a26362);
        errorText = api<ErrorText>(0x6c2d048c);
        if (!initialize || !exit || !enumerate || !create || !destroy || !load || !save ||
            !getBase || !read || !set || !remove) return;
        if (const auto code = initialize()) { error += L" " + explain(code); return; }
        unload = exit;
        std::array<void*, 64> gpus{};
        uint32_t gpuCount = 0;
        if (const auto code = enumerate(gpus.data(), &gpuCount); code || !gpuCount) {
            if (code) error += L" " + explain(code);
            return;
        }
        if (const auto code = create(&session)) { error = explain(code); return; }
        if (const auto code = load(session)) { error = explain(code); return; }
        if (const auto code = getBase(session, &base)) { error = explain(code); return; }
        error.clear();
    }

    Driver(const Driver&) = delete;
    Driver& operator=(const Driver&) = delete;
    ~Driver() {
        if (session && destroy) destroy(session);
        if (unload) unload();
        if (library) FreeLibrary(library);
    }

    Text explain(int code) const {
        char description[64]{};
        Text detail = L"NVAPI " + std::to_wstring(code);
        if (errorText && !errorText(code, description)) {
            detail += L" ";
            for (const char ch : description) {
                if (!ch) break;
                detail += static_cast<wchar_t>(static_cast<unsigned char>(ch));
            }
        }
        return detail;
    }
};

struct Reading {
    std::optional<SettingValue> effective, overrideValue;
    Text error;
};

Reading get(const Driver& driver, const PresetSetting& desired) {
    NvSetting setting{};
    setting.version = settingVersion;
    const auto code = driver.read(driver.session, driver.base, desired.id, &setting);
    if (code == settingNotFound) return {};
    if (code) return {{}, {}, driver.explain(code)};
    const bool owned = setting.location == currentProfile && !setting.currentPredefined;
    const auto& source = setting.currentPredefined && setting.predefinedValid ? setting.predefined : setting.current;
    SettingValue value;
    if (setting.type == dword) value = source.number;
    else if (setting.type == wideString) {
        const auto end = std::ranges::find(source.string, L'\0');
        if (end == std::end(source.string))
            return {{}, {}, translate(L"Invalid string returned by the driver.", L"Драйвер вернул некорректную строку.")};
        value = Text(source.string, end);
    } else {
        return {{}, {}, translate(L"Unexpected setting type returned by the driver.", L"Драйвер вернул неожиданный тип настройки.")};
    }
    return {value, owned ? std::optional{value} : std::nullopt, {}};
}

int stage(const Driver& driver, uint32_t id, const std::optional<SettingValue>& value) {
    if (!value) return driver.remove(driver.session, driver.base, id);
    NvSetting setting{};
    setting.version = settingVersion;
    setting.id = id;
    setting.location = currentProfile;
    if (const auto number = std::get_if<uint32_t>(&*value)) {
        setting.type = dword;
        setting.current.number = *number;
    } else {
        setting.type = wideString;
        const auto& text = std::get<Text>(*value);
        std::ranges::copy(text, setting.current.string);
    }
    return driver.set(driver.session, driver.base, &setting);
}

struct SavedValue {
    uint32_t type = 0;
    uint32_t number = 0;
    wchar_t string[stringLimit]{};
};
struct Backup {
    uint32_t version = backupVersion;
    uint32_t size = count;
    uint64_t changed = 0;
    std::array<SavedValue, count> values{};
};

void remember(SavedValue& old, const std::optional<SettingValue>& value) {
    if (!value) return;
    if (const auto number = std::get_if<uint32_t>(&*value)) {
        old.type = 1;
        old.number = *number;
    } else {
        old.type = 2;
        std::ranges::copy(std::get<Text>(*value), old.string);
    }
}

std::optional<SettingValue> prior(const SavedValue& old) {
    if (old.type == 1) return SettingValue{old.number};
    if (old.type == 2) return SettingValue{Text(old.string)};
    return {};
}

struct BackupRead { std::unique_ptr<Backup> data; DWORD error = 0; };
BackupRead readBackup() {
    auto backup = std::make_unique<Backup>();
    DWORD bytes = sizeof(Backup);
    const auto code = RegGetValueW(HKEY_LOCAL_MACHINE, backupKey, backupName, RRF_RT_REG_BINARY | RRF_SUBKEY_WOW6464KEY,
                                   nullptr, backup.get(), &bytes);
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return {};
    if (code) return {nullptr, static_cast<DWORD>(code)};
    if (bytes != sizeof(Backup) || backup->version != backupVersion || backup->size != count ||
        !backup->changed || backup->changed >> count ||
        std::ranges::any_of(backup->values, [](const auto& entry) {
            return entry.type > 2 || (entry.type == 2 && std::ranges::find(entry.string, L'\0') == std::end(entry.string));
        })) return {nullptr, ERROR_INVALID_DATA};
    return {std::move(backup), 0};
}

DWORD saveBackup(const Backup& backup) {
    return static_cast<DWORD>(RegSetKeyValueW(HKEY_LOCAL_MACHINE, backupKey, backupName, REG_BINARY, &backup, sizeof(backup)));
}

DWORD clearBackup() {
    return static_cast<DWORD>(RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, backupKey, backupName));
}

struct PresetLock {
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Global\\TweakGrid-NVIDIA-V4");
    DWORD status = mutex ? WaitForSingleObject(mutex, 0) : WAIT_FAILED;
    bool held() const { return status == WAIT_OBJECT_0 || status == WAIT_ABANDONED; }
    ~PresetLock() {
        if (held()) ReleaseMutex(mutex);
        if (mutex) CloseHandle(mutex);
    }
};

Text atSetting(const PresetSetting& setting, const Text& detail) {
    return identifier(setting.id) + L"  " + setting.name + L"  /  " + detail;
}

std::array<Reading, count> readSettings(const Driver& driver) {
    std::array<Reading, count> result;
    for (size_t i = 0; i < count; ++i) result[i] = get(driver, preset[i]);
    return result;
}
}

NvidiaV4Report inspectNvidiaV4() {
    NvidiaV4Report report;
    report.total = count;
    const Driver driver;
    if (!driver.error.empty()) { report.detail = driver.error; return report; }
    report.readable = true;
    const auto backup = readBackup();
    report.hasUndo = backup.data != nullptr;
    bool error = backup.error != 0;
    const auto readings = readSettings(driver);
    // Probe the nonmatching fields in a disposable DRS session. No SaveSettings is
    // called here, so a driver-rejected value can be reported without changing DRS.
    for (size_t i = 0; i < count; ++i) {
        const auto& reading = readings[i];
        if (reading.effective == preset[i].value) ++report.matched;
        else {
            Text detail = reading.error;
            if (detail.empty()) {
                const auto code = stage(driver, preset[i].id, preset[i].value);
                if (code == settingNotFound) {
                    ++report.unsupported;
                    detail = translate(L"Unsupported by this driver.", L"Текущий драйвер не поддерживает параметр.");
                } else if (code) {
                    detail = driver.explain(code);
                    error = true;
                } else {
                    detail = (reading.effective ? displayValue(*reading.effective) : translate(L"Not set", L"Не задано")) +
                        L" -> " + displayValue(preset[i].value);
                }
            } else error = true;
            report.detail += atSetting(preset[i], detail) + L"\r\n";
        }
    }
    report.canApply = !error && !report.hasUndo && report.matched + report.unsupported < count;
    if (backup.error) report.detail += translate(L"Could not read the undo record. ", L"Не удалось прочитать запись отката. ") +
                                     windowsError(backup.error);
    return report;
}

Text changeNvidiaV4(bool undo) {
    if (!isAdmin()) return translate(L"Administrator access required.", L"Требуются права администратора.");
    const PresetLock lock;
    if (!lock.held()) return translate(L"Another V4 operation is running.", L"Уже выполняется другая операция V4.");
    const Driver driver;
    if (!driver.error.empty()) return driver.error;
    auto saved = readBackup();
    if (saved.error) return windowsError(saved.error);
    if (undo && !saved.data)
        return translate(L"No V4 restore point on this PC.", L"На этом ПК нет сохранённого отката V4.");
    if (!undo && saved.data)
        return translate(L"A V4 restore point already exists. Use Undo V4 first.", L"Уже есть сохранённая копия V4. Сначала выполните откат.");

    auto backup = undo ? std::move(saved.data) : std::make_unique<Backup>();
    const auto readings = readSettings(driver);
    uint64_t writes = 0;
    for (size_t i = 0; i < count; ++i) {
        if (undo && !(backup->changed & (uint64_t{1} << i))) continue;
        const auto& reading = readings[i];
        if (!reading.error.empty()) return atSetting(preset[i], reading.error);
        if (undo) {
            if (reading.overrideValue == prior(backup->values[i])) continue;
            if (reading.overrideValue != preset[i].value)
                return atSetting(preset[i], translate(L"Changed outside Tweak Grid. Undo left the profile untouched.",
                                                     L"Параметр изменён вне Tweak Grid. Профиль не затронут откатом."));
        } else {
            if (reading.effective == preset[i].value) continue;
            remember(backup->values[i], reading.overrideValue);
        }
        writes |= uint64_t{1} << i;
    }

    if (!undo && !writes) return {};
    uint64_t skipped = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto bit = uint64_t{1} << i;
        if (!(writes & bit)) continue;
        const auto next = undo ? prior(backup->values[i]) : std::optional{preset[i].value};
        const auto code = stage(driver, preset[i].id, next);
        if (code == settingNotFound && !undo) {
            skipped |= bit;
            writes &= ~bit;
            continue;
        }
        if (code) return atSetting(preset[i], driver.explain(code));
        const auto staged = get(driver, preset[i]);
        if (!staged.error.empty()) return atSetting(preset[i], staged.error);
        if (undo ? staged.overrideValue != next : staged.overrideValue != preset[i].value)
            return atSetting(preset[i], translate(L"The driver did not stage the requested value.",
                                                 L"Драйвер не подготовил запрошенное значение."));
    }
    if (!undo) {
        if (!writes)
            return translate(L"The driver rejected all remaining V4 settings.", L"Драйвер отклонил все оставшиеся настройки V4.");
        backup->changed = writes;
        if (const auto code = saveBackup(*backup)) return windowsError(code);
    }
    if (writes) {
        if (const auto code = driver.save(driver.session))
            return translate(L"NVIDIA did not confirm the save. The restore point was kept. ",
                             L"NVIDIA не подтвердила сохранение. Точка отката сохранена. ") + driver.explain(code);
    }
    const Driver verify;
    if (!verify.error.empty()) return verify.error;
    for (size_t i = 0; i < count; ++i) {
        const auto bit = uint64_t{1} << i;
        if ((undo && !(backup->changed & bit)) || (skipped & bit)) continue;
        const auto read = get(verify, preset[i]);
        if (!read.error.empty()) return atSetting(preset[i], read.error);
        if (undo ? read.overrideValue != prior(backup->values[i]) :
            (backup->changed & bit) ? read.overrideValue != preset[i].value : read.effective != preset[i].value)
            return atSetting(preset[i], translate(L"Readback differs. The restore point was kept.",
                                                   L"Проверка выявила другое значение. Точка отката сохранена."));
    }
    if (undo) {
        if (const auto code = clearBackup()) return windowsError(code);
    }
    return {};
}

Text testNvidiaV4() {
    const Driver driver;
    if (!driver.error.empty()) return driver.error;
    const auto before = readSettings(driver);
    bool testedChange = false;
    for (size_t i = 0; i < count; ++i) {
        const auto& field = preset[i];
        if (!before[i].error.empty()) return atSetting(field, before[i].error);
        SettingValue desired = field.value;
        if (before[i].effective == field.value) {
            if (field.id != 1686376) continue;
            desired = uint32_t{1}; // The documented alternative for Negative LOD bias.
        }
        const auto code = stage(driver, field.id, desired);
        if (code == settingNotFound) continue;
        if (code) return atSetting(field, driver.explain(code));
        const auto staged = get(driver, field);
        if (staged.overrideValue != desired)
            return atSetting(field, staged.error.empty() ? L"Staged setting readback mismatch." : staged.error);
        SavedValue snapshot;
        remember(snapshot, before[i].overrideValue);
        if (const auto code = stage(driver, field.id, prior(snapshot))) return atSetting(field, driver.explain(code));
        if (const auto restored = get(driver, field); restored.overrideValue != before[i].overrideValue)
            return atSetting(field, L"Staged rollback readback mismatch.");
        testedChange = true;
    }
    // Deliberately discard the session without saving the driver database.
    return testedChange ? Text{} : L"The driver did not accept a dry-run change.";
}
