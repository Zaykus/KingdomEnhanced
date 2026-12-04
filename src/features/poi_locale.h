#pragma once
#include <string>
#include <utility>
#include <vector>
#include "arabic_shaper.h"

inline std::string TranslatePOIToArabic(const std::string& name) {
    // Ordered longest-key-first for deterministic partial matching
    static const std::pair<const char*, const char*> s_poiDict[] = {
        { "Town Center / Castle", "قلعة المملكة" },
        { "Stone Shrine (Quarry)", "ضريح العصر الحجري" },
        { "Cliff Portal (Cave)", "بوابة الكهف والمنحدر" },
        { "Iron Shrine (Mine)", "ضريح العصر الحديدي" },
        { "Pegasus (Olympus)", "بيغاسوس (الحصان المجنح)" },
        { "Freya's Cat Cart", "عربة قطط فريا" },
        { "Cerberus (Hades)", "سيربيروس (حارس العالم السفلي)" },
        { "Persephone Hermit", "ناسك بيرسيفوني" },
        { "Demolisher Hermit", "ناسك الهدم" },
        { "Day & Night Horse", "حصان الليل والنهار" },
        { "Egyptian Chariot", "العربة المصرية" },
        { "Skeleton Horse", "الحصان الهيكلي" },
        { "Javelin Statue", "تمثال رماة الرمح" },
        { "Pikeman Statue", "تمثال حملة الرماح" },
        { "Destroyed Portal", "بوابة مدمرة" },
        { "Berserker Hermit", "ناسك الهائجين" },
        { "Gamigin (Deer)", "جاميجين (غزال سحري)" },
        { "Egypt Chariot", "العربة المصرية" },
        { "Builder Statue", "تمثال عمال البناء" },
        { "Ballista Hermit", "ناسك العرادة" },
        { "Ballista Tower", "برج العرادة" },
        { "Warrior Hermit", "ناسك المحاربين" },
        { "Treasure Chest", "صندوق الكنز" },
        { "Molossian Hound", "كلب حراسة وفي" },
        { "Stamina Horse", "حصان قوة التحمل" },
        { "Kingdom Border", "حدود المملكة" },
        { "Farmer Statue", "تمثال المزارعين" },
        { "Citizen House", "منزل المواطنين" },
        { "Default Horse", "الحصان الافتراضي" },
        { "Archer Statue", "تمثال رماة السهام" },
        { "Knight Statue", "تمثال الفرسان" },
        { "Shadow Spider", "عنكبوت الظلال العملاق" },
        { "Stable Hermit", "ناسك الإسطبل" },
        { "Rainbow Pony", "المهر القوسي" },
        { "Flyer (Squid)", "وحش طائر (سارق الرعايا)" },
        { "War Horn Wall", "سور بوق الحرب" },
        { "Archer Tower", "برج رماة السهام" },
        { "Bakery Hermit", "ناسك المخبز" },
        { "Crown Stealer", "سارق التيجان" },
        { "Undead Steed", "حصان الأموات الأحياء" },
        { "Water Kelpie", "كيلبي (حصان الماء)" },
        { "Ruined Portal", "بوابة مدمرة" },
        { "Stone Quarry", "منجم الحجارة" },
        { "Vagrant Camp", "مخيم المتشردين" },
        { "Midas Donkey", "حمار ميداس الذهبي" },
        { "Hippocampus", "حصان البحر الأسطوري" },
        { "Greed Portal", "بوابة الطمع" },
        { "Masked Greed", "وحش طمع مدرع" },
        { "Burst Horse", "حصان الاندفاع السريع" },
        { "Golden Boar", "خنزير بري ذهبي" },
        { "Swift Horse", "حصان سريع" },
        { "Crocodile", "تمساح النيل" },
        { "Black Cat", "القط الأسود المقدس" },
        { "Scorpion", "عقرب الصحراء العملاق" },
        { "Scarab", "الجعران المقدس" },
        { "Lurker", "المتربص (وحش الكمين)" },
        { "Camel", "جمل الصحراء" },
        { "Merchant House", "منزل التاجر" },
        { "Beggar Camp", "مخيم المتشردين" },
        { "Horn Hermit", "ناسك البوق" },
        { "Fire Hermit", "ناسك النار" },
        { "Sun Chariot", "عربة الشمس" },
        { "Stag Beetle", "خنفساء عملاقة" },
        { "Dock Portal", "بوابة الميناء البحري" },
        { "Lighthouse", "المنارة البحرية" },
        { "Fire Tower", "برج النيران" },
        { "Great Stag", "أيل الغابة العظيم" },
        { "Great Bear", "دب مفترس" },
        { "Dire Wolf", "ذئب الغابة المتوحش" },
        { "Iron Mine", "منجم الحديد" },
        { "Gem Chest", "صندوق الجواهر" },
        { "Hermitage", "صومعة ناسك" },
        { "Greedling", "وحش طمع صغير" },
        { "Farmhouse", "مزرعة" },
        { "Cat Cart", "عربة القطط" },
        { "Warhorse", "حصان حربي" },
        { "Sleipnir", "سليبنير (ثماني القوائم)" },
        { "Campfire", "مخيم المملكة" },
        { "Reindeer", "رنة قطبية" },
        { "Breeder", "وحش طمع عملاق" },
        { "Chimera", "كيميرا أسطورية" },
        { "Griffin", "غريفين أسطوري" },
        { "Unicorn", "أحادي القرن" },
        { "Vagrant", "متشرد" },
        { "Quarry", "منجم الحجارة" },
        { "Lizard", "تنين السحلية" },
        { "Castle", "قلعة المملكة" },
        { "Banker", "الخزينة الملكية" },
        { "Shrine", "ضريح البركة" },
        { "Statue", "تمثال" },
        { "Portal", "بوابة" },
        { "Chest", "صندوق الكنز" },
        { "Golem", "الغولم الصخري" },
        { "Wharf", "رصيف القارب" },
        { "Dock", "الميناء البحري" },
        { "Boat", "القارب الملكي" },
        { "Wall", "سور المملكة" },
        { "Building", "منشأة" },
        { "Enemy", "عدو" },
        { "Mount", "حصان/ممتطى" },
        { "Special", "معلم خاص" },
        { "Camp", "مخيم" },
    };

    // Preserve trailing count suffix like "Vagrant Camp (2)" or "Wall x3"
    std::string base = name;
    std::string tailSuffix;
    if (!base.empty() && base.back() == ')') {
        size_t lp = base.rfind(" (");
        if (lp != std::string::npos) {
            bool digitsOnly = true;
            for (size_t i = lp + 2; i + 1 < base.size(); ++i) {
                if (base[i] < '0' || base[i] > '9') { digitsOnly = false; break; }
            }
            if (digitsOnly) {
                tailSuffix = base.substr(lp);
                base = base.substr(0, lp);
            }
        }
    }

    for (const auto& pair : s_poiDict) {
        if (base == pair.first) {
            return std::string(pair.second) + tailSuffix;
        }
    }
    for (const auto& pair : s_poiDict) {
        if (pair.first[0] != '\0' && base.find(pair.first) != std::string::npos) {
            return std::string(pair.second) + tailSuffix;
        }
    }
    return name;
}

inline std::string FormatLocalizedPOIName(const std::string& rawName, bool shapeForDisplay = true) {
    std::string ar = TranslatePOIToArabic(rawName);
    if (shapeForDisplay && HasArabic(ar)) {
        return ShapeDynamic(ar);
    }
    return ar;
}
