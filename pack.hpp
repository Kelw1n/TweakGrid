#pragma once

#include "engine.hpp"
#include <initializer_list>
#include <span>

struct PackPayload {
    unsigned resource;
    const wchar_t* relative;
    const wchar_t* sha256;
};

struct PackTool {
    const wchar_t* path;
    const wchar_t* english;
    const wchar_t* russian;
    const wchar_t* executable;
    bool confirm;
    std::initializer_list<PackPayload> files;
};

struct PackApp {
    const wchar_t* identity;
    const wchar_t* english;
    const wchar_t* russian;
    const wchar_t* installId;
    bool traditional = false;
};

std::span<const PackTool> packTools();
std::span<const PackApp> packApps();
std::optional<DWORD> readPackApps();
DWORD removePackApp(size_t index);
DWORD startPackAppInstall(size_t index, HANDLE& process);
bool testPackInstaller();
Text packAppStatus(std::optional<DWORD> installedApps);
Text packSystemStatus();
Text packContents();
bool verifyPackTools();
DWORD launchBundledPackTool(size_t index, bool verifyOnly = false);
DWORD openPackUri(HWND owner, const wchar_t* uri);

DWORD waitForPackProcess(HANDLE process);
bool packSelfTest();
