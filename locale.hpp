#pragma once

#include "engine.hpp"

enum class Language { English, Russian };

Language uiLanguage();
Language storedLanguage();
bool setUiLanguage(Language language, bool save = false);
const wchar_t* tr(const wchar_t* english);
Text localizedText(const Text& english);
Text tweakLabel(const Tweak& tweak);
bool localizationSelfTest();
