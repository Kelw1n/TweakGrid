#pragma once
#include "tools.hpp"
#include <set>
using Snapshot = std::map<Text, Text>;
Text pcReport();
Text impactLabel(const Tweak& tweak);
Text impactExplanation(const Tweak& tweak);
Text compatibility(const Tweak& tweak, const Report& report);
Snapshot captureState(const std::vector<Tweak>& tweaks, const std::vector<Report>& reports);
Text compareState(const Snapshot& previous, const Snapshot& current);
std::optional<Snapshot> loadState(Text& error);
bool saveState(const Snapshot& snapshot, Text& error);
std::set<Text> favoriteIds();
bool saveFavoriteIds(const std::set<Text>& ids);
bool editProfileMetadata(HWND parent, Text& name, Text& description);
Text featureDataDirectory();
bool featuresSelfTest();
