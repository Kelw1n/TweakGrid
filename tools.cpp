#include "tools.hpp"
#include "locale.hpp"

#include <commdlg.h>
#include <array>
#include <charconv>
#include <cmath>
#include <iomanip>
#include <map>
#include <numeric>
#include <sstream>

namespace {
std::optional<std::string> fileBytes(const Text& path, size_t limit, Text& error) {
    const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) { error = windowsError(GetLastError()); return {}; }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || static_cast<uint64_t>(size.QuadPart) > limit) {
        CloseHandle(file);
        error = L"Empty file or size limit exceeded.";
        return {};
    }
    std::string data(static_cast<size_t>(size.QuadPart), '\0');
    DWORD count = 0;
    const auto ok = ReadFile(file, data.data(), static_cast<DWORD>(data.size()), &count, nullptr);
    CloseHandle(file);
    if (!ok || count != data.size()) { error = L"Could not read the complete file."; return {}; }
    return data;
}

Text fromUtf8(std::string_view input) {
    if (input.starts_with("\xEF\xBB\xBF")) input.remove_prefix(3);
    const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input.data(),
                                            static_cast<int>(input.size()), nullptr, 0);
    Text value(length, L'\0');
    if (length) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input.data(),
                                     static_cast<int>(input.size()), value.data(), length);
    return value;
}

Text oneLine(Text value) {
    std::ranges::replace(value, L'\r', L' ');
    std::ranges::replace(value, L'\n', L' ');
    return value;
}

Text serialize(const Profile& profile) {
    std::wostringstream out;
    out << L"RELIC 2 " << (profile.irq ? L"IRQ" : L"TWEAK") << L"\n";
    out << L"N " << std::quoted(oneLine(profile.name)) << L"\n";
    out << L"D " << std::quoted(oneLine(profile.description)) << L"\n";
    if (profile.irq) {
        out << L"C " << std::quoted(oneLine(profile.topology)) << L"\n";
        for (const auto& item : profile.devices)
            out << L"I " << std::quoted(oneLine(item.id)) << L" " << std::quoted(oneLine(item.hardware)) << L" "
                << std::quoted(oneLine(item.location)) << L" " << std::quoted(oneLine(item.name)) << L" "
                << std::quoted(oneLine(item.cpus)) << L"\n";
    } else {
        for (const auto& id : profile.rows) out << L"S " << std::quoted(id) << L"\n";
        for (const auto& item : profile.edits)
            out << L"V " << std::quoted(item.row) << L" " << item.index << L" "
                << std::quoted(item.field) << L" " << std::quoted(item.value) << L"\n";
    }
    return out.str();
}

std::optional<Profile> parseProfile(const Text& content, Text& error) {
    if (content.size() > 256 * 1024 || content.find(L'\0') != Text::npos) {
        error = L"Invalid profile size or embedded null character.";
        return {};
    }
    std::wistringstream file(content);
    Text header;
    std::getline(file, header);
    if (header.ends_with(L'\r')) header.pop_back();
    if (header != L"RELIC 1 IRQ" && header != L"RELIC 1 TWEAK" && header != L"RELIC 2 IRQ" && header != L"RELIC 2 TWEAK") {
        error = L"Unsupported profile format.";
        return {};
    }
    Profile profile;
    profile.irq = header.ends_with(L"IRQ");
    bool named = false, described = false;
    Text line;
    size_t lineNumber = 1;
    while (std::getline(file, line)) {
        ++lineNumber;
        std::wistringstream record(line);
        wchar_t type = 0;
        if (!(record >> type)) continue;
        bool ok = false;
        if (type == L'N' || type == L'D') {
            auto& field = type == L'N' ? profile.name : profile.description;
            auto& seen = type == L'N' ? named : described;
            ok = !seen && !!(record >> std::quoted(field)) && field.size() <= (type == L'N' ? 128u : 2048u);
            seen = true;
        } else if (!profile.irq && type == L'S') {
            Text id;
            ok = !!(record >> std::quoted(id)) && !id.empty() && id.size() <= 128 &&
                 std::ranges::find(profile.rows, id) == profile.rows.end();
            if (ok) profile.rows.push_back(id);
        } else if (!profile.irq && type == L'V') {
            ProfileEdit entry{};
            ok = !!(record >> std::quoted(entry.row) >> entry.index >> std::quoted(entry.field) >> std::quoted(entry.value)) &&
                 entry.index < 1024 && entry.value.size() <= 32 &&
                 std::ranges::none_of(profile.edits, [&](const ProfileEdit& other) {
                     return other.row == entry.row && other.index == entry.index;
                 });
            if (ok) profile.edits.push_back(std::move(entry));
        } else if (profile.irq && type == L'C') {
            ok = profile.topology.empty() && !!(record >> std::quoted(profile.topology)) && !profile.topology.empty();
        } else if (profile.irq && type == L'I') {
            IrqProfileEntry item;
            ok = !!(record >> std::quoted(item.id) >> std::quoted(item.hardware) >> std::quoted(item.location) >>
                     std::quoted(item.name) >> std::quoted(item.cpus)) && !item.id.empty() &&
                 !item.hardware.empty() && parseProcessors(item.cpus, 64) && profile.devices.size() < 128 &&
                 std::ranges::none_of(profile.devices, [&](const IrqProfileEntry& other) { return item.id == other.id; });
            if (ok) profile.devices.push_back(std::move(item));
        }
        record >> std::ws;
        if (!ok || !record.eof() || lineNumber > 4096) {
            error = L"Invalid profile data at line " + std::to_wstring(lineNumber) + L".";
            return {};
        }
    }
    if (profile.irq ? profile.topology.empty() || profile.devices.empty() : profile.rows.empty()) {
        error = L"The profile has no usable entries.";
        return {};
    }
    return profile;
}

struct Note { const wchar_t* id; const wchar_t* ru; const wchar_t* fitEn; const wchar_t* fitRu; };
constexpr Note notes[] = {
#include "notes.inc"
};
}

Text fileDialog(HWND owner, bool save, const wchar_t* filter, const wchar_t* extension) {
    wchar_t name[32768]{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = filter;
    dialog.lpstrFile = name;
    dialog.nMaxFile = static_cast<DWORD>(std::size(name));
    dialog.lpstrDefExt = extension;
    dialog.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                   (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    return (save ? GetSaveFileNameW(&dialog) : GetOpenFileNameW(&dialog)) ? name : L"";
}

bool writeTextFile(const Text& path, const Text& content, Text& error) {
    const auto size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, content.data(), static_cast<int>(content.size()),
                                          nullptr, 0, nullptr, nullptr);
    if (size <= 0) { error = L"Could not encode UTF-8."; return false; }
    std::string bytes(size, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, content.data(), static_cast<int>(content.size()),
                        bytes.data(), size, nullptr, nullptr);
    const auto temporary = path + L".tmp." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64());
    const auto file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) { error = windowsError(GetLastError()); return false; }
    DWORD count = 0;
    const auto written = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr) &&
                         count == bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (written && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    error = written ? windowsError(GetLastError()) : L"Could not finish writing the file.";
    DeleteFileW(temporary.c_str());
    return false;
}

bool saveProfile(const Text& path, const Profile& profile, Text& error) {
    const auto text = serialize(profile);
    const auto bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (bytes <= 0 || bytes > 256 * 1024) { error = L"Profile exceeds the supported UTF-8 size limit."; return false; }
    return parseProfile(text, error).has_value() && writeTextFile(path, text, error);
}

std::optional<Profile> loadProfile(const Text& path, Text& error) {
    const auto bytes = fileBytes(path, 256 * 1024, error);
    if (!bytes) return {};
    return parseProfile(fromUtf8(*bytes), error);
}

Text tweakNotes(const Tweak& tweak) {
    const auto entry = std::ranges::find_if(notes, [&](const Note& note) { return tweak.id == note.id; });
    if (entry == std::end(notes)) return tweak.description;
    const Text english = tweak.description + L"\r\n" + entry->fitEn;
    const Text russian = Text(entry->ru) + L"\r\n" + entry->fitRu;
    return uiLanguage() == Language::Russian ? russian : english;
}

bool toolsSelfTest() {
    const auto language=uiLanguage();
    const auto mouse=std::ranges::find(catalog(),L"mouse-accel",&Tweak::id);
    if(mouse==catalog().end())return false;
    setUiLanguage(Language::Russian);const auto russianNote=tweakNotes(*mouse);
    setUiLanguage(Language::English);const auto englishNote=tweakNotes(*mouse);
    setUiLanguage(language);
    if(russianNote.find(mouse->description)!=Text::npos || englishNote.find(mouse->description)==Text::npos)return false;
    Text error;
    const Profile input{false, {}, {L"priority-separation"}, {{L"priority-separation", 0, L"Win32PrioritySeparation", L"24"}}, {}};
    auto named = input; named.name = L"My profile"; named.description = L"Notes";
    const auto metadata = parseProfile(serialize(named), error);
    if (!metadata || metadata->name != named.name || metadata->description != named.description) return false;
    const auto profile = parseProfile(serialize(input), error);
    const auto irq = parseProfile(L"RELIC 1 IRQ\nC \"CPU\"\nI \"id\" \"hw\" \"loc\" \"name\" \"0, 1\"\n", error);
    const bool parsed = profile && profile->edits.size() == 1 && profile->edits[0].value == L"24" && irq &&
        irq->devices[0].cpus == L"0, 1" && !parseProfile(L"RELIC 1 TWEAK\nS \"a\"\nS \"a\"\n", error);
    if (!parsed || parseProfile(Text(L"RELIC 1 TWEAK\nS \"bad") + L'\0' + L"id\"\n", error) ||
        parseProfile(Text(256 * 1024 + 1, L' '), error)) return false;
    wchar_t tempDirectory[MAX_PATH + 1]{};
    const auto length = GetTempPathW(static_cast<DWORD>(std::size(tempDirectory)), tempDirectory);
    if (!length || length >= std::size(tempDirectory)) return false;
    const auto prefix = Text(tempDirectory) + L"RelicTunerTest-" + std::to_wstring(GetCurrentProcessId()) +
                        L"-" + std::to_wstring(GetTickCount64());
    const auto profilePath = prefix + L".relic";
    Profile oversized;
    oversized.irq = true;
    oversized.topology = L"CPU";
    oversized.devices.push_back({L"id", Text(100000, L'\x4e00'), L"location", L"name", L"0"});
    if (saveProfile(profilePath, oversized, error) || GetFileAttributesW(profilePath.c_str()) != INVALID_FILE_ATTRIBUTES) return false;
    if (!saveProfile(profilePath, input, error)) return false;
    const auto saved = loadProfile(profilePath, error);
    const auto profileRemoved = DeleteFileW(profilePath.c_str());
    return saved && profileRemoved && saved->rows == input.rows && saved->edits.size() == 1 &&
           saved->edits[0].value == L"24";
}
