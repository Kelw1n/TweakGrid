#pragma once
#include "engine.hpp"

struct ProfileEdit { Text row; size_t index; Text field; Text value; };
struct IrqProfileEntry { Text id, hardware, location, name, cpus; };
struct Profile {
    bool irq = false;
    Text topology;
    std::vector<Text> rows;
    std::vector<ProfileEdit> edits;
    std::vector<IrqProfileEntry> devices;
    Text name, description;
};

Text fileDialog(HWND owner, bool save, const wchar_t* filter, const wchar_t* extension);
bool writeTextFile(const Text& path, const Text& content, Text& error);
bool saveProfile(const Text& path, const Profile& profile, Text& error);
std::optional<Profile> loadProfile(const Text& path, Text& error);
Text tweakNotes(const Tweak& tweak);

bool toolsSelfTest();
