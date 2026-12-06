#pragma once
#include "engine.hpp"
#include <span>

enum class Asset { Device = 101, Pci, Power, CpMono, Relicus, FontLicense, GuideLicense,
                   Cru, CruReset, CruRestart, CruRestart64, CruLicense };
enum class CruAction { Editor, Reset, Restart };
std::span<const BYTE> asset(Asset id);
bool verifyAsset(Asset id, const wchar_t* expected);
bool verifyAssets();
DWORD launchBundledDevice();
DWORD launchBundledCru(CruAction action);

class AssetDirectory {
    Text directory_;
    HANDLE directoryHandle_ = INVALID_HANDLE_VALUE;
    std::vector<std::pair<Text, HANDLE>> files_;
    std::vector<Text> folders_;
public:
    explicit AssetDirectory(bool allowStandardUser = false);
    ~AssetDirectory();
    AssetDirectory(const AssetDirectory&) = delete;
    AssetDirectory& operator=(const AssetDirectory&) = delete;
    Text add(Asset id, const wchar_t* name, bool lock = true);
    const Text& path() const { return directory_; }
};
