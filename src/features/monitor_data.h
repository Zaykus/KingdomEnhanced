#pragma once
#include <string>
#include <vector>
#include <memory>

enum class MonitorPointCategory {
    Building = 0,
    Camp,
    Enemy,
    Mount,
    Special
};

enum class DayPhase {
    Day = 0,
    Dusk,
    Night,
    BloodMoon
};

enum class SeasonType {
    Spring = 0,
    Summer,
    Autumn,
    Winter
};

struct MonitorPoint {
    float x = 0.0f;
    float y = 0.0f;
    std::string key;
    std::string name;
    std::string nameZh;
    std::string nameKo;
    MonitorPointCategory category = MonitorPointCategory::Special;
    int campPeople = -1;
    int durability = 0;
    int maxDurability = 0;
    int upgradeCost = 0;
    std::string status;
    std::string statusZh;
    std::string statusKo;
};

struct PointList {
    std::shared_ptr<std::vector<MonitorPoint>> ptr;
    PointList() : ptr(std::make_shared<std::vector<MonitorPoint>>()) {}
    PointList(std::shared_ptr<std::vector<MonitorPoint>> p) : ptr(p ? p : std::make_shared<std::vector<MonitorPoint>>()) {}
    PointList(const PointList& o) = default;
    PointList& operator=(const PointList& o) = default;

    std::vector<MonitorPoint>& vec() {
        if (!ptr) ptr = std::make_shared<std::vector<MonitorPoint>>();
        return *ptr;
    }
    const std::vector<MonitorPoint>& vec() const {
        static const std::vector<MonitorPoint> s_empty;
        return ptr ? *ptr : s_empty;
    }
    auto begin() const { return vec().begin(); }
    auto end() const { return vec().end(); }
    auto begin() { return vec().begin(); }
    auto end() { return vec().end(); }
    size_t size() const { return ptr ? ptr->size() : 0; }
    bool empty() const { return !ptr || ptr->empty(); }
    const MonitorPoint& operator[](size_t i) const { return vec()[i]; }
    MonitorPoint& operator[](size_t i) { return vec()[i]; }
    void push_back(const MonitorPoint& pt) { vec().push_back(pt); }
    void clear() { if (ptr) ptr->clear(); }
    void reserve(size_t n) { vec().reserve(n); }
};

struct EnemyCluster {
    float x = 0.0f;
    float distance = 0.0f;
    int direction = 0; // -1 = moving Left, 1 = moving Right
    int totalCount = 0;
    int greedlings = 0;
    int masked = 0;
    int floaters = 0;
    int breeders = 0;
    int crownStealers = 0;
};

struct MonitorPlayerInfo {
    int id = 0;
    float x = 0.0f;
    float y = 0.0f;
    int coins = 0;
    int gems = 0;
    int bagTotal = 0;
    std::string mountName = "Default Horse";
    float stamina = 1.0f;       // 0.0f - 1.0f
    float fedTime = 0.0f;       // Seconds remaining on fed boost
    bool isTired = false;       // True when mount is winded/exhausted
    std::string abilityState;   // Ready, Cooldown, Active
};

struct WallDefenseAlert {
    bool leftBreached = false;
    bool rightBreached = false;
    float leftHpPct = 1.0f;
    float rightHpPct = 1.0f;
    float leftX = 0.0f;
    float rightX = 0.0f;
    int leftTier = 0;
    int rightTier = 0;
};

struct LaborAlert {
    int idleVagrants = 0;
    int unassignedHammers = 0;
    int unassignedBows = 0;
    int queuedBuilds = 0;
    bool shortageActive = false;
    std::string message;
};

struct MonitorSnapshot {
    bool playing = false;
    int island = 1;
    int day = 1;
    int islandDays = 1;
    float currentTime = 12.0f;
    int bankCoins = 0;
    bool bankUnlocked = false;
    SeasonType season = SeasonType::Spring;
    DayPhase phase = DayPhase::Day;
    int daysUntilBloodMoon = -1; // 0 = tonight, >0 = days remaining, -1 = unknown/none
    float leftBound = -300.0f;
    float rightBound = 300.0f;
    float castleX = 0.0f;
    bool hasCastleX = false;
    bool stoneUnlocked = false;
    bool ironUnlocked = false;

    // Population Census
    int totalCitizens = 0;
    int vagrants = 0;
    int peasants = 0;           // Recruited unemployed peasants
    int archers = 0;
    int builders = 0;
    int farmers = 0;
    int knights = 0;            // Total knights (squires + promoted)
    int squires = 0;            // Unupgraded knights
    int promotedKnights = 0;    // Upgraded / promoted knights
    int pikemen = 0;            // Spearmen / Pikemen (DLC/Base)
    int ninjas = 0;             // Ninjas (Shogun DLC)
    int berserkers = 0;         // Berserkers (Norse DLC)
    int javelinThrowers = 0;    // Javelin Throwers (Pharaoh Lands DLC)

    int standingWalls = 0;
    int intactPortals = 0;

    MonitorPlayerInfo player;
    PointList points;
    std::vector<EnemyCluster> enemyClusters;
    WallDefenseAlert wallAlert;
    LaborAlert laborAlert;

    bool hasProximity = false;
    MonitorPoint proximityPoint;
};
