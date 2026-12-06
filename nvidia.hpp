#pragma once

#include "engine.hpp"

struct NvidiaV4Report {
    bool readable = false;
    bool canApply = false;
    bool hasUndo = false;
    size_t matched = 0;
    size_t total = 0;
    size_t unsupported = 0;
    Text detail;
};

NvidiaV4Report inspectNvidiaV4();
Text changeNvidiaV4(bool undo);
Text testNvidiaV4();
