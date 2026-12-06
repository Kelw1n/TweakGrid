#include "locale.hpp"

#include <string_view>

namespace {
Language current = Language::English;
constexpr wchar_t preferences[] = LR"(SOFTWARE\WindowsPackTweaker)";
constexpr wchar_t key[] = L"UiLanguage";

struct Entry { const wchar_t* en; const wchar_t* ru; };
constexpr Entry controls[] = {
#include "strings-ru.inc"
};
constexpr Entry phrases[] = {
#include "phrases-ru.inc"
};
constexpr Entry titles[] = {
#include "labels-ru.inc"
};

template<size_t count>
const wchar_t* lookup(const Entry (&entries)[count], std::wstring_view text) {
    const auto it = std::ranges::find(entries, text, &Entry::en);
    return it == std::end(entries) ? nullptr : it->ru;
}
}

Language uiLanguage() { return current; }

Language storedLanguage() {
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, preferences, key, RRF_RT_REG_DWORD,
                     nullptr, &value, &size) == ERROR_SUCCESS && value == 1) return Language::Russian;
    return Language::English;
}

bool setUiLanguage(Language language, bool save) {
    current = language;
    SetThreadUILanguage(language == Language::Russian ? MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT) :
                                                        MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US));
    if (!save) return true;
    const DWORD value = language == Language::Russian ? 1 : 0;
    return RegSetKeyValueW(HKEY_CURRENT_USER, preferences, key, REG_DWORD, &value, sizeof(value)) == ERROR_SUCCESS;
}

const wchar_t* tr(const wchar_t* english) {
    if (current == Language::English) return english;
    if (const auto translated = lookup(controls, english)) return translated;
    return english;
}

Text localizedText(const Text& english) {
    if (current == Language::English || english.empty()) return english;
    if (const auto translated = lookup(controls, english)) return translated;
    // Engines keep their messages and identifiers stable. Translate display phrases
    // only, leaving registry paths and quoted data available for comparison.
    Text out;
    const std::wstring_view source(english);
    bool quoted = false;
    for (size_t offset = 0; offset < source.size();) {
        if (source[offset] == L'«') quoted = true;
        if (source[offset] == L'»') quoted = false;
        const bool boundary = !offset || source[offset - 1] == L'\n' || source[offset - 1] == L' ' ||
                              source[offset] == L' ' || source[offset] == L',' || source[offset] == L'.';
        const Entry* longest = nullptr;
        size_t length = 0;
        if (!quoted && boundary) {
            for (const auto& entry : phrases) {
                const std::wstring_view phrase(entry.en);
                if (phrase.size() > length && source.substr(offset).starts_with(phrase)) {
                    length = phrase.size();
                    longest = &entry;
                }
            }
        }
        if (longest) { out += longest->ru; offset += length; }
        else out += source[offset++];
    }
    return out;
}

Text tweakLabel(const Tweak& tweak) {
    if (current == Language::Russian)
        if (const auto translated = lookup(titles, tweak.id)) return translated;
    return tweak.name;
}

bool localizationSelfTest() {
    if (std::size(titles) != catalog().size()) return false;
    setUiLanguage(Language::Russian);
    const bool localized = Text(tr(L"LOAD PROFILE")) == L"ЗАГРУЗИТЬ" &&
        std::ranges::all_of(catalog(), [](const Tweak& tweak) { return lookup(titles, tweak.id) != nullptr; }) &&
        localizedText(L"Target: SZ «Current: Low»\r\nCurrent: not set") ==
            L"Цель: SZ «Current: Low»\r\nСейчас: не задано";
    setUiLanguage(Language::English);
    return localized && Text(tr(L"LOAD PROFILE")) == L"LOAD PROFILE";
}
