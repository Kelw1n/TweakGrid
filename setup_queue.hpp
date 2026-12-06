#pragma once
#include "engine.hpp"

enum class SetupState { Ready, Running, Done, Pending, Failed };
struct SetupStep {
    Text id;
    Text device;
    Text edits;
    SetupState state = SetupState::Ready;
    Text session;
    Text result;
    bool operator==(const SetupStep&) const = default;
};

std::optional<std::vector<SetupStep>> loadSetupQueue();
DWORD saveSetupQueue(const std::vector<SetupStep>& steps);
std::optional<Tweak> setupTweak(const SetupStep& step);
bool setupQueueSelfTest();
