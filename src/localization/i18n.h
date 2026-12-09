#pragma once
#include <string>

enum class Lang {
    English = 0,
    Chinese = 1,
    Korean  = 2,
    Spanish = 3,
    German  = 4,
    French  = 5,
    Arabic  = 6
};

void SetLanguage(Lang lang);
Lang GetLanguage();
bool IsRTL();

// Returns localized text shaped for display (Arabic RTL strings are shaped & reordered;
// format templates containing printf specifiers are kept raw so snprintf doesn't break)
const char* TR(const char* key);

// Returns the raw unshaped UTF-8 localized string (pass raw strings when nesting %s into TR_FMT)
const char* TR_RAW(const char* key);

// Formats a localized template string and shapes/reorders the final result for Arabic RTL
std::string TR_FMT(const char* key, ...);

const char* GetLanguageName(Lang lang);
const std::string& GetAllChineseGlyphText();
