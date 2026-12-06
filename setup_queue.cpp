#include "setup_queue.hpp"
#include <array>

namespace {
constexpr wchar_t key[] = LR"(SOFTWARE\WindowsPackTweaker)";
constexpr wchar_t value[] = L"SetupQueueV1";
constexpr size_t maxSteps = 120, maxChars = 65536;
constexpr wchar_t separator = L'\x1f';

std::vector<Text> split(const Text& text, wchar_t delimiter) {
    std::vector<Text> fields;
    for (size_t start = 0;;) {
        const size_t end = text.find(delimiter, start);
        fields.push_back(text.substr(start, end == Text::npos ? end : end - start));
        if (end == Text::npos) return fields;
        start = end + 1;
    }
}

Text encode(const std::vector<SetupStep>& steps) {
    Text data;
    for (const auto& step : steps) {
        const std::array fields{step.id, step.device, step.edits,
            std::to_wstring(static_cast<int>(step.state)), step.session, step.result};
        for (size_t i = 0; i < fields.size(); ++i) {
            if (i) data += separator;
            for (const auto ch : fields[i]) data += ch == separator || ch == L'\n' || ch == L'\r' ? L' ' : ch;
        }
        data += L'\n';
    }
    return data;
}

std::optional<std::vector<SetupStep>> decode(const Text& data) {
    if (data.size() > maxChars || data.find(L'\0') != Text::npos) return {};
    std::vector<SetupStep> steps;
    for (const auto& line : split(data, L'\n')) {
        if (line.empty()) continue;
        const auto fields = split(line, separator);
        if (fields.size() != 6 || fields[0].empty() || fields[0].size() > 128 || fields[1].size() > 512 ||
            fields[2].size() > 4096 || fields[3].size() != 1 || fields[3][0] < L'0' || fields[3][0] > L'4' ||
            fields[4].size() > 128 || steps.size() >= maxSteps ||
            std::ranges::find(steps, fields[0], &SetupStep::id) != steps.end()) return {};
        steps.push_back({fields[0], fields[1], fields[2], static_cast<SetupState>(fields[3][0] - L'0'), fields[4], fields[5]});
    }
    return steps;
}
std::optional<Text> queueData(const std::vector<SetupStep>& steps) {
    if (steps.size() > maxSteps) return {};
    for (const auto& step : steps) for (const auto* field : {&step.id, &step.device, &step.edits, &step.session})
        if (std::ranges::any_of(*field, [](wchar_t ch) { return ch < 32; })) return {};
    auto text = encode(steps);
    if (text.size() >= maxChars || !decode(text)) return {};
    return text;
}

}

std::optional<std::vector<SetupStep>> loadSetupQueue() {
    DWORD bytes = 0;
    const auto code = RegGetValueW(HKEY_CURRENT_USER, key, value, RRF_RT_REG_SZ, nullptr, nullptr, &bytes);
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) return std::vector<SetupStep>{};
    if (code || bytes < sizeof(wchar_t) || bytes > maxChars * sizeof(wchar_t) || bytes % sizeof(wchar_t)) return {};
    Text text(bytes / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, key, value, RRF_RT_REG_SZ, nullptr, text.data(), &bytes) ||
        bytes < sizeof(wchar_t) || bytes % sizeof(wchar_t)) return {};
    text.resize(bytes / sizeof(wchar_t) - 1);
    return decode(text);
}

DWORD saveSetupQueue(const std::vector<SetupStep>& steps) {
    const auto text = queueData(steps);
    if (!text) return ERROR_INVALID_DATA;
    return RegSetKeyValueW(HKEY_CURRENT_USER, key, value, REG_SZ, text->c_str(),
                          static_cast<DWORD>((text->size() + 1) * sizeof(wchar_t)));
}

std::optional<Tweak> setupTweak(const SetupStep& step) {
    const auto current = currentTweak(step.id);
    if (!current) return {};
    auto tweak = *current;
    if (tweak.binding != Binding::None &&
        !bindDriverDevice(tweak, step.device.empty() ? selectedDriverDevice(tweak.binding) : step.device)) return {};
    if (step.edits.empty()) return tweak;
    for (auto& target : tweak.targets) target.enabled = false;
    for (const auto& edit : split(step.edits, L';')) {
        if (edit.empty()) continue;
        const auto colon = edit.find(L':');
        if (colon == Text::npos || !colon || colon > 4) return {};
        const auto digits = edit.substr(0, colon);
        if (digits.find_first_not_of(L"0123456789") != Text::npos) return {};
        const size_t index = std::stoul(digits);
        const auto input = edit.substr(colon + 1);
        if (index >= tweak.targets.size() || tweak.targets[index].enabled ||
            !setCustomValue(tweak, index, input, input == L"!")) return {};
        tweak.targets[index].enabled = true;
    }
    if (std::ranges::none_of(tweak.targets, &Target::enabled)) return {};
    return tweak;
}

bool setupQueueSelfTest() {
    const std::vector<SetupStep> source{
        {L"app:9MZ95KL8MR0L", {}, {}, SetupState::Done},
        {L"mouse-accel", {}, {}, SetupState::Pending, L"some-session", L"Verified\r\nWaiting"}
    };
    const auto parsed = decode(encode(source));
    if (!parsed || parsed->size() != source.size() || (*parsed)[1].session != source[1].session ||
        (*parsed)[1].state != SetupState::Pending || (*parsed)[1].result != L"Verified  Waiting" ||
        decode(encode({source[0], source[0]}))) return false;
    return setupTweak({L"mouse-accel"}).has_value() && !setupTweak({L"bad-tweak"}) &&
        !setupTweak({L"mouse-accel", {}, L";;;"}) &&
        !setupTweak({L"keyboard-delay", {}, L"0:9;"}) &&
        setupTweak({L"keyboard-delay", {}, L"0:2;"}).has_value() &&
        queueData(source).has_value() && queueData({}).has_value() &&
        !queueData({source[0], source[0]}) &&
        !queueData({{Text(129, L'x')}}) &&
        !queueData({{L"bad\nidentity"}}) &&
        !queueData({{L"mouse-accel", {}, {}, static_cast<SetupState>(9)}});
}
