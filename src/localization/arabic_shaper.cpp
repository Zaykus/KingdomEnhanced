#include "arabic_shaper.h"
#include <vector>
#include <cstdint>
#include <algorithm>

struct ArabicCharForms {
    uint32_t base;
    uint32_t isolated;
    uint32_t finalForm;
    uint32_t initial;
    uint32_t medial;
    bool connectsPrev;
    bool connectsNext;
};

static const ArabicCharForms kArabicTable[] = {
    { 0x0621, 0xFE80, 0xFE80, 0xFE80, 0xFE80, false, false }, // Hamza
    { 0x0622, 0xFE81, 0xFE82, 0xFE81, 0xFE82, true,  false }, // Alef with Madda
    { 0x0623, 0xFE83, 0xFE84, 0xFE83, 0xFE84, true,  false }, // Alef with Hamza Above
    { 0x0624, 0xFE85, 0xFE86, 0xFE85, 0xFE86, true,  false }, // Waw with Hamza
    { 0x0625, 0xFE87, 0xFE88, 0xFE87, 0xFE88, true,  false }, // Alef with Hamza Below
    { 0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C, true,  true  }, // Yeh with Hamza
    { 0x0627, 0xFE8D, 0xFE8E, 0xFE8D, 0xFE8E, true,  false }, // Alef
    { 0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92, true,  true  }, // Beh
    { 0x0629, 0xFE93, 0xFE94, 0xFE93, 0xFE94, true,  false }, // Teh Marbuta
    { 0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98, true,  true  }, // Teh
    { 0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C, true,  true  }, // Theh
    { 0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0, true,  true  }, // Jeem
    { 0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4, true,  true  }, // Hah
    { 0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8, true,  true  }, // Khah
    { 0x062F, 0xFEA9, 0xFEAA, 0xFEA9, 0xFEAA, true,  false }, // Dal
    { 0x0630, 0xFEAB, 0xFEAC, 0xFEAB, 0xFEAC, true,  false }, // Thal
    { 0x0631, 0xFEAD, 0xFEAE, 0xFEAD, 0xFEAE, true,  false }, // Reh
    { 0x0632, 0xFEAF, 0xFEB0, 0xFEAF, 0xFEB0, true,  false }, // Zain
    { 0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4, true,  true  }, // Seen
    { 0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8, true,  true  }, // Sheen
    { 0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC, true,  true  }, // Sad
    { 0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0, true,  true  }, // Dad
    { 0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4, true,  true  }, // Tah
    { 0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8, true,  true  }, // Zah
    { 0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC, true,  true  }, // Ain
    { 0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0, true,  true  }, // Ghain
    { 0x0640, 0x0640, 0x0640, 0x0640, 0x0640, true,  true  }, // Tatweel
    { 0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4, true,  true  }, // Feh
    { 0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8, true,  true  }, // Qaf
    { 0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC, true,  true  }, // Kaf
    { 0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0, true,  true  }, // Lam
    { 0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4, true,  true  }, // Meem
    { 0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8, true,  true  }, // Noon
    { 0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC, true,  true  }, // Heh
    { 0x0648, 0xFEED, 0xFEEE, 0xFEED, 0xFEEE, true,  false }, // Waw
    { 0x0649, 0xFEEF, 0xFEF0, 0xFEEF, 0xFEF0, true,  false }, // Alef Maksura
    { 0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4, true,  true  }, // Yeh
    { 0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59, true,  true  }, // Peh
    { 0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D, true,  true  }, // Tcheh
    { 0x0698, 0xFB8A, 0xFB8B, 0xFB8A, 0xFB8B, true,  false }, // Jeh
    { 0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95, true,  true  }  // Gaf
};

static const size_t kArabicTableSize = sizeof(kArabicTable) / sizeof(kArabicTable[0]);

static const ArabicCharForms* FindArabicChar(uint32_t cp) {
    for (size_t i = 0; i < kArabicTableSize; ++i) {
        if (kArabicTable[i].base == cp) return &kArabicTable[i];
    }
    return nullptr;
}

static bool IsArabicDiacritic(uint32_t cp) {
    return (cp >= 0x0610 && cp <= 0x061A) ||
           (cp >= 0x064B && cp <= 0x065F) ||
           cp == 0x0670 ||
           (cp >= 0x06D6 && cp <= 0x06ED);
}

static bool IsArabicPresentationForm(uint32_t cp) {
    return (cp >= 0xFB50 && cp <= 0xFDFF) ||
           (cp >= 0xFE70 && cp <= 0xFEFF);
}

static bool IsEasternArabicDigit(uint32_t cp) {
    return (cp >= 0x0660 && cp <= 0x0669) ||
           (cp >= 0x06F0 && cp <= 0x06F9);
}

static bool IsArabicCodepoint(uint32_t cp) {
    return (cp >= 0x0600 && cp <= 0x06FF) ||
           (cp >= 0x0750 && cp <= 0x077F) ||
           (cp >= 0x08A0 && cp <= 0x08FF) ||
           IsArabicPresentationForm(cp);
}

// Check if a character is strong LTR (Latin letters)
static bool IsStrongLTR(uint32_t cp) {
    return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z');
}

// Check if a character is a number / digit
static bool IsDigit(uint32_t cp) {
    return (cp >= '0' && cp <= '9');
}

bool HasArabic(const std::string& str) {
    const unsigned char* p = (const unsigned char*)str.c_str();
    while (*p) {
        if (*p < 0x80) {
            p++;
            continue;
        }
        uint32_t cp = 0;
        if ((*p & 0xE0) == 0xC0 && p[1]) {
            cp = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
            p += 2;
        } else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) {
            cp = ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (uint32_t)(p[2] & 0x3F);
            p += 3;
        } else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
            cp = ((uint32_t)(p[0] & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) | ((uint32_t)(p[2] & 0x3F) << 6) | (uint32_t)(p[3] & 0x3F);
            p += 4;
        } else {
            p++;
            continue;
        }
        if (IsArabicCodepoint(cp)) return true;
    }
    return false;
}

static std::vector<uint32_t> Utf8ToUtf32(const std::string& str) {
    std::vector<uint32_t> cps;
    const unsigned char* p = (const unsigned char*)str.c_str();
    while (*p) {
        uint32_t cp = 0;
        if (*p < 0x80) {
            cp = *p++;
        } else if ((*p & 0xE0) == 0xC0) {
            cp = (*p++ & 0x1F) << 6;
            if (*p) cp |= (*p++ & 0x3F);
        } else if ((*p & 0xF0) == 0xE0) {
            cp = (*p++ & 0x0F) << 12;
            if (*p) cp |= (*p++ & 0x3F) << 6;
            if (*p) cp |= (*p++ & 0x3F);
        } else if ((*p & 0xF8) == 0xF0) {
            cp = (*p++ & 0x07) << 18;
            if (*p) cp |= (*p++ & 0x3F) << 12;
            if (*p) cp |= (*p++ & 0x3F) << 6;
            if (*p) cp |= (*p++ & 0x3F);
        } else {
            p++;
        }
        if (cp) cps.push_back(cp);
    }
    return cps;
}

static std::string Utf32ToUtf8(const std::vector<uint32_t>& cps) {
    std::string out;
    out.reserve(cps.size() * 3);
    for (uint32_t cp : cps) {
        if (cp < 0x80) {
            out.push_back((char)cp);
        } else if (cp < 0x800) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }
    return out;
}

// Helper to check if a UTF-8 string contains active printf format specifiers (%d, %s, %.1f, etc.)
static bool HasFormatSpecifiers(const std::string& str) {
    for (size_t i = 0; i + 1 < str.size(); ++i) {
        if (str[i] != '%') continue;
        if (str[i + 1] == '%') {
            i++; // skip escaped %%
            continue;
        }
        size_t j = i + 1;
        while (j < str.size() && (str[j] == '-' || str[j] == '+' || str[j] == ' ' || str[j] == '#' || str[j] == '0')) j++;
        while (j < str.size() && str[j] >= '0' && str[j] <= '9') j++;
        if (j < str.size() && str[j] == '.') {
            j++;
            while (j < str.size() && str[j] >= '0' && str[j] <= '9') j++;
        }
        if (j + 1 < str.size() && ((str[j] == 'h' && str[j + 1] == 'h') || (str[j] == 'l' && str[j + 1] == 'l'))) {
            j += 2;
        } else if (j < str.size() && (str[j] == 'h' || str[j] == 'l' || str[j] == 'j' || str[j] == 'z' || str[j] == 't' || str[j] == 'L')) {
            j++;
        }
        if (j < str.size()) {
            char sp = str[j];
            if (sp == 'd' || sp == 'i' || sp == 'u' || sp == 'o' || sp == 'x' || sp == 'X' ||
                sp == 'f' || sp == 'F' || sp == 'e' || sp == 'E' || sp == 'g' || sp == 'G' ||
                sp == 'a' || sp == 'A' || sp == 'c' || sp == 's' || sp == 'p' || sp == 'n') {
                return true;
            }
        }
    }
    return false;
}

static std::string ShapeSingleLine(const std::string& line) {
    if (!HasArabic(line)) return line;

    std::vector<uint32_t> rawCps = Utf8ToUtf32(line);
    if (rawCps.empty()) return line;

    // Guard against double-shaping/double-reversing already-shaped presentation forms
    for (uint32_t c : rawCps) {
        if (IsArabicPresentationForm(c)) return line;
    }

    // Strip Arabic combining diacritics before shaping so joining stays intact and
    // stb_truetype (without OpenType GPOS mark positioning) doesn't detach or offset marks.
    std::vector<uint32_t> cps;
    cps.reserve(rawCps.size());
    for (uint32_t c : rawCps) {
        if (!IsArabicDiacritic(c)) cps.push_back(c);
    }

    size_t n = cps.size();
    if (n == 0) return "";

    // Phase 1: Contextual Shaping & Lam-Alif ligatures
    std::vector<uint32_t> shaped;
    shaped.reserve(n);

    for (size_t i = 0; i < n; ++i) {
        uint32_t c = cps[i];

        // Lam-Alif Ligatures
        if (c == 0x0644 && (i + 1 < n)) {
            uint32_t next = cps[i + 1];
            uint32_t isoLig = 0, finLig = 0;
            if (next == 0x0627)      { isoLig = 0xFEFB; finLig = 0xFEFC; } // Lam + Alef
            else if (next == 0x0622) { isoLig = 0xFEF5; finLig = 0xFEF6; } // Lam + Alef Madda
            else if (next == 0x0623) { isoLig = 0xFEF7; finLig = 0xFEF8; } // Lam + Alef Hamza Above
            else if (next == 0x0625) { isoLig = 0xFEF9; finLig = 0xFEFA; } // Lam + Alef Hamza Below

            if (isoLig != 0) {
                bool prevConnects = false;
                if (i > 0) {
                    const ArabicCharForms* prev = FindArabicChar(cps[i - 1]);
                    if (prev && prev->connectsNext) prevConnects = true;
                }
                shaped.push_back(prevConnects ? finLig : isoLig);
                ++i; // skip next
                continue;
            }
        }

        const ArabicCharForms* cur = FindArabicChar(c);
        if (!cur) {
            shaped.push_back(c);
            continue;
        }

        bool prevConnects = false;
        bool nextConnects = false;

        if (i > 0) {
            const ArabicCharForms* prev = FindArabicChar(cps[i - 1]);
            if (prev && prev->connectsNext && cur->connectsPrev) {
                prevConnects = true;
            }
        }

        if (i + 1 < n) {
            const ArabicCharForms* next = FindArabicChar(cps[i + 1]);
            if (next && next->connectsPrev && cur->connectsNext) {
                nextConnects = true;
            }
        }

        if (!prevConnects && !nextConnects) {
            shaped.push_back(cur->isolated);
        } else if (prevConnects && !nextConnects) {
            shaped.push_back(cur->finalForm);
        } else if (!prevConnects && nextConnects) {
            shaped.push_back(cur->initial);
        } else {
            shaped.push_back(cur->medial);
        }
    }

    // Phase 2: Visual Bidi Reordering for LTR renderer (Dear ImGui)
    enum CharType { TypeRTL, TypeLTR, TypeNeutral };
    std::vector<CharType> types(shaped.size());
    for (size_t i = 0; i < shaped.size(); ++i) {
        uint32_t c = shaped[i];
        if (IsDigit(c) || IsEasternArabicDigit(c) || IsStrongLTR(c)) {
            types[i] = TypeLTR;
        } else if ((c == '+' || c == '-' || c == '~' || c == 0x00D7) &&
                   i + 1 < shaped.size() && IsDigit(shaped[i + 1]) &&
                   (i == 0 || !IsDigit(shaped[i - 1]))) {
            // Keep numeric signs/operators (+10, -5, ~50, ×2) glued to the number in LTR order
            types[i] = TypeLTR;
        } else if (c == '%' && i > 0 && IsDigit(shaped[i - 1])) {
            // Keep trailing % glued to numbers (50%)
            types[i] = TypeLTR;
        } else if (IsArabicCodepoint(c)) {
            types[i] = TypeRTL;
        } else {
            types[i] = TypeNeutral;
        }
    }

    // Resolve Neutrals:
    // In an overall Arabic string, neutrals (spaces, colons, brackets, punctuation)
    // adopt RTL unless immediately flanked by LTR characters on BOTH sides.
    for (size_t i = 0; i < shaped.size(); ++i) {
        if (types[i] == TypeNeutral) {
            CharType prevStrong = TypeRTL;
            for (int p = (int)i - 1; p >= 0; --p) {
                if (types[p] != TypeNeutral) {
                    prevStrong = types[p];
                    break;
                }
            }
            CharType nextStrong = TypeRTL;
            for (size_t f = i + 1; f < shaped.size(); ++f) {
                if (types[f] != TypeNeutral) {
                    nextStrong = types[f];
                    break;
                }
            }

            if (prevStrong == TypeLTR && nextStrong == TypeLTR) {
                types[i] = TypeLTR;
            } else {
                types[i] = TypeRTL;
            }
        }
    }

    // Group into contiguous RTL and LTR runs
    struct BidiRun {
        std::vector<uint32_t> chars;
        bool isRTL;
    };
    std::vector<BidiRun> runs;
    BidiRun curRun;
    curRun.isRTL = (types[0] == TypeRTL);

    for (size_t i = 0; i < shaped.size(); ++i) {
        bool isR = (types[i] == TypeRTL);
        if (isR == curRun.isRTL) {
            curRun.chars.push_back(shaped[i]);
        } else {
            if (!curRun.chars.empty()) runs.push_back(curRun);
            curRun.chars.clear();
            curRun.isRTL = isR;
            curRun.chars.push_back(shaped[i]);
        }
    }
    if (!curRun.chars.empty()) runs.push_back(curRun);

    // Because the overall text flow is RTL, the sequence of runs is reversed:
    std::reverse(runs.begin(), runs.end());

    std::vector<uint32_t> visual;
    visual.reserve(shaped.size());

    for (auto& run : runs) {
        if (run.isRTL) {
            // Reverse character order inside RTL runs so LTR renderer draws them in correct reading order
            std::reverse(run.chars.begin(), run.chars.end());
            for (uint32_t c : run.chars) {
                // Mirror brackets in RTL runs
                if (c == '(') c = ')';
                else if (c == ')') c = '(';
                else if (c == '[') c = ']';
                else if (c == ']') c = '[';
                else if (c == '{') c = '}';
                else if (c == '}') c = '{';
                visual.push_back(c);
            }
        } else {
            // LTR runs (numbers, Latin words like "4K", "F1", "+10") keep their internal order intact
            for (uint32_t c : run.chars) {
                visual.push_back(c);
            }
        }
    }

    return Utf32ToUtf8(visual);
}

static std::string ShapeInternal(const std::string& input, bool skipIfFormatSpecifiers) {
    if (!HasArabic(input)) return input;

    // Preserve Dear ImGui '##id' / '###id' suffix untouched
    size_t idPos = input.find("##");
    std::string visible = (idPos != std::string::npos) ? input.substr(0, idPos) : input;
    std::string idSuffix = (idPos != std::string::npos) ? input.substr(idPos) : "";

    if (!HasArabic(visible)) return input;
    if (skipIfFormatSpecifiers && HasFormatSpecifiers(visible)) {
        return input;
    }

    // Preserve top-to-bottom line order across newlines
    std::string result;
    result.reserve(visible.size() * 2 + idSuffix.size());
    size_t start = 0;
    while (start <= visible.size()) {
        size_t nl = visible.find('\n', start);
        if (nl == std::string::npos) {
            result += ShapeSingleLine(visible.substr(start));
            break;
        }
        result += ShapeSingleLine(visible.substr(start, nl - start));
        result.push_back('\n');
        start = nl + 1;
    }

    result += idSuffix;
    return result;
}

std::string ShapeArabic(const std::string& input) {
    return ShapeInternal(input, true);
}

std::string ShapeDynamic(const std::string& input) {
    return ShapeInternal(input, false);
}
