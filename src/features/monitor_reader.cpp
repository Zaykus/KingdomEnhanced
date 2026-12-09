#include "menu.h"
#include "monitor_reader.h"
#include "monitor_catalog.h"
#include "il2cpp.h"
#include "cheats.h"
#include "config.h"
#include <atomic>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <vector>
#include <unordered_set>
#include <unordered_map>

static SRWLOCK s_snapshotLock = SRWLOCK_INIT;
static MonitorSnapshot s_cachedSnapshot;

// Event-driven UnitCacheManager for Peasants & Ninjas (Zero periodic FindObjectsOfType polling)
static SRWLOCK s_unitCacheLock = SRWLOCK_INIT;
static std::unordered_set<void*> s_livePeasants;
static std::unordered_set<void*> s_liveNinjas;
static int s_unitCacheSeededIsland = -1;

typedef void (*t_UnitLifecycle)(void* self, const void* mi);
static t_UnitLifecycle o_PeasantOnEnable  = nullptr;
static t_UnitLifecycle o_PeasantOnDisable = nullptr;
static t_UnitLifecycle o_NinjaOnEnable    = nullptr;
static t_UnitLifecycle o_NinjaOnDisable   = nullptr;

static void hk_PeasantOnEnable(void* self, const void* mi) {
    if (o_PeasantOnEnable) o_PeasantOnEnable(self, mi);
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_unitCacheLock);
        s_livePeasants.insert(self);
        ReleaseSRWLockExclusive(&s_unitCacheLock);
    }
}

static void hk_PeasantOnDisable(void* self, const void* mi) {
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_unitCacheLock);
        s_livePeasants.erase(self);
        ReleaseSRWLockExclusive(&s_unitCacheLock);
    }
    if (o_PeasantOnDisable) o_PeasantOnDisable(self, mi);
}

static void hk_NinjaOnEnable(void* self, const void* mi) {
    if (o_NinjaOnEnable) o_NinjaOnEnable(self, mi);
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_unitCacheLock);
        s_liveNinjas.insert(self);
        ReleaseSRWLockExclusive(&s_unitCacheLock);
    }
}

static volatile LONG s_forcePoiRescan = 0;

static volatile LONG s_softPoiRefresh = 0;
static SRWLOCK s_pendingFarmlandLock = SRWLOCK_INIT;
static std::vector<void*> s_pendingFarmlands;

void InvalidateMapPois() {
    InterlockedExchange(&s_forcePoiRescan, 1);
}

static void RequestSoftPoiRefresh() {
    InterlockedExchange(&s_softPoiRefresh, 1);
}

typedef void (*t_CBCComplete)(void* self, bool incrementStats, const void* mi);
static t_CBCComplete o_CBCComplete = nullptr;
static void hk_CBCComplete(void* self, bool incrementStats, const void* mi) {
    if (o_CBCComplete) o_CBCComplete(self, incrementStats, mi);
    if (!g_isExiting) {
        RequestSoftPoiRefresh();
        LogVerbose("BUILD", "Construction completed -> soft POI refresh");
    }
}

typedef void (*t_KingdomAddObj)(void* self, void* obj, const void* mi);
static t_KingdomAddObj o_KAddWall = nullptr;
static t_KingdomAddObj o_KAddFarmhouse = nullptr;
static t_KingdomAddObj o_KAddFarmland = nullptr;
static void hk_KAddWall(void* self, void* wall, const void* mi) {
    if (o_KAddWall) o_KAddWall(self, wall, mi);
    if (!g_isExiting) {
        RequestSoftPoiRefresh();
        LogVerbose("BUILD", "Wall registered -> soft POI refresh");
    }
}
static void hk_KAddFarmhouse(void* self, void* house, const void* mi) {
    if (o_KAddFarmhouse) o_KAddFarmhouse(self, house, mi);
    if (!g_isExiting) {
        RequestSoftPoiRefresh();
        LogVerbose("BUILD", "Farmhouse registered -> soft POI refresh");
    }
}
static void hk_KAddFarmland(void* self, void* land, const void* mi) {
    if (o_KAddFarmland) o_KAddFarmland(self, land, mi);
    if (!g_isExiting) {
        if (land) {
            AcquireSRWLockExclusive(&s_pendingFarmlandLock);
            if (s_pendingFarmlands.size() < 64) s_pendingFarmlands.push_back(land);
            ReleaseSRWLockExclusive(&s_pendingFarmlandLock);
        }
        RequestSoftPoiRefresh();
    }
}

typedef void (*t_BCSpawnHouse)(void* self, const void* mi);
static t_BCSpawnHouse o_BCSpawnHouse = nullptr;
static void hk_BCSpawnHouse(void* self, const void* mi) {
    if (o_BCSpawnHouse) o_BCSpawnHouse(self, mi);
    if (!g_isExiting) {
        InvalidateMapPois();
        LogVerbose("BUILD", "Citizen house spawned -> refreshing map POIs");
    }
}

static void hk_NinjaOnDisable(void* self, const void* mi) {
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_unitCacheLock);
        s_liveNinjas.erase(self);
        ReleaseSRWLockExclusive(&s_unitCacheLock);
    }
    if (o_NinjaOnDisable) o_NinjaOnDisable(self, mi);
}

// Reflection types & methods
static void* g_cManagers            = nullptr;
static void* g_mi_Managers_get_Inst = nullptr;
static void* g_mi_mgr_get_Kingdom   = nullptr;
static void* g_mi_mgr_get_Director  = nullptr;
static void* g_mi_mgr_get_Game      = nullptr;

static size_t s_off_mgrKingdom  = 0;
static size_t s_off_mgrDirector = 0;
static size_t s_off_mgrGame     = 0;
static size_t s_off_mgrWorld    = 0;

static size_t s_off_kArchers    = 0;
static size_t s_off_kWorkers    = 0;
static size_t s_off_kKnights    = 0;
static size_t s_off_kBeggars    = 0;
static size_t s_off_kFarmers    = 0;
static size_t s_off_kPikemen    = 0;
static size_t s_off_kBerserkers = 0;
static size_t s_off_kJavelins   = 0;
static size_t s_off_kOuterWall  = 0;
static size_t s_off_kIntactWall = 0;
static size_t s_off_kCastle     = 0;
static size_t s_off_kCampfirePos = 0;
static size_t s_off_kBanker     = 0;
static size_t s_off_castleCoinCount = 0;
static size_t s_off_bankerStashed   = 0;
static size_t s_off_kWalls      = 0;
static size_t s_off_kFarmHouses = 0;
static size_t s_off_kSpawnedSteeds = 0;
static size_t s_off_kWasPromoted= 0;
static size_t s_off_kRank       = 0;

static void* g_mi_k_get_ArcherCount = nullptr;
static void* g_mi_k_get_KnightCount = nullptr;
static void* g_mi_k_get_Workers     = nullptr;
static void* g_mi_k_get_Farmers     = nullptr;
static void* g_mi_k_get_Beggars     = nullptr;
static void* g_mi_k_get_Pikemen     = nullptr;
static void* g_mi_k_get_Berserkers  = nullptr;
static void* g_mi_k_get_Javelins    = nullptr;
static void* g_mi_k_get_JavelinCount= nullptr;

static void* g_cDirector               = nullptr;
static void* g_mi_get_TotalDaysInReign = nullptr;
static void* g_mi_get_CurrentIslandDays= nullptr;
static void* g_mi_get_CurrentSeason    = nullptr;
static size_t s_off_totalDaysInReign   = 0;
static size_t s_off_currentIslandDays  = 0;
static size_t s_off_currentTime        = 0;

static void* g_cGame                  = nullptr;
static void* g_mi_get_currentLand     = nullptr;
static size_t s_off_currentLand       = 0;

static void* g_cWallet                = nullptr;
static void* g_mi_wallet_get_Coins    = nullptr;
static void* g_mi_wallet_get_Gems     = nullptr;
static void* g_mi_wallet_get_TotalCapacity = nullptr;
static size_t s_off_walletCoins       = 0;
static size_t s_off_walletGems        = 0;
static size_t s_off_walletCapacity    = 0;

static size_t s_off_playerWallet      = 0;
static size_t s_off_playerSteed       = 0;
static void*  g_mi_player_get_steed   = nullptr;
static size_t s_off_steedStamina      = 0;
static size_t s_off_steedWellFed      = 0;
static size_t s_off_steedTired        = 0;
static size_t s_off_steedType         = 0;
static void*  g_mi_steed_get_Stamina  = nullptr;
static void*  g_mi_steed_get_WellFed  = nullptr;
static void*  g_mi_steed_get_Tired    = nullptr;
static void*  g_mi_steed_get_IsTired  = nullptr;
static void*  g_mi_steed_get_steedType= nullptr;
static void*  g_mi_Time_get_time      = nullptr;

typedef void* (*t_GetName)(void*, const void*);
static void*    g_mi_GetName          = nullptr;
static t_GetName g_fn_GetName         = nullptr;

// Cached POI types
static void* g_typeWall      = nullptr;
static void* g_typeCastle    = nullptr;
static void* g_typeCamp      = nullptr;
static void* g_typeMerchantSpawner = nullptr;
static void* g_typePortal    = nullptr;
static void* g_typeEnemy     = nullptr;
static void* g_typeChest     = nullptr;
static void* g_typeBoat      = nullptr;
static void* g_typeWharf     = nullptr;
static void* g_typeStatue    = nullptr;
static void* g_typeCabin     = nullptr;
static void* g_typeSteedSpawn= nullptr;
static void* g_typeSteed     = nullptr;
static void* g_typeFarmhouse = nullptr;
static void* g_typeMine       = nullptr;
static void* g_typeQuarry     = nullptr;
static void* g_typeCampfire   = nullptr;
static void* g_typeCitizenHouse = nullptr;
static void* g_typeFarmland   = nullptr;
static void* g_typeMtOlympusStatue = nullptr;
static void* g_typeTimedStatue = nullptr;
static void* g_typeTimeStatue = nullptr;
static void* g_typeCrownStatue = nullptr;
static void* g_typeRulerStatue = nullptr;
static void* g_typeThorStatue = nullptr;
static void* g_typeMasonShrine = nullptr;
static void* g_typeEraUpgrade = nullptr;
static void* g_typeForge      = nullptr;
static void* g_typeGemChest   = nullptr;

static SRWLOCK s_readerInitLock = SRWLOCK_INIT;
static std::atomic<bool> s_readerInited{false};

static void* GetTypeObj(const char* name) {
    void* klass = FindClass("Assembly-CSharp", "", name);
    if (!klass) return nullptr;
    void* type = il2cpp_class_get_type(klass);
    if (!type) return nullptr;
    return il2cpp_type_get_object(type);
}

void InitMonitorReader() {
    if (s_readerInited.load(std::memory_order_acquire)) return;
    AcquireSRWLockExclusive(&s_readerInitLock);
    if (s_readerInited.load(std::memory_order_relaxed)) {
        ReleaseSRWLockExclusive(&s_readerInitLock);
        return;
    }

    // Managers singleton & properties
    g_cManagers = FindClass("Assembly-CSharp", "", "Managers");
    if (g_cManagers) {
        g_mi_Managers_get_Inst = FindMethod(g_cManagers, "get_Inst", 0);
        g_mi_mgr_get_Kingdom   = FindMethod(g_cManagers, "get_kingdom", 0);
        g_mi_mgr_get_Director  = FindMethod(g_cManagers, "get_director", 0);
        g_mi_mgr_get_Game      = FindMethod(g_cManagers, "get_game", 0);

        s_off_mgrKingdom  = FieldOffset(g_cManagers, "kingdom");
        if (!s_off_mgrKingdom) s_off_mgrKingdom = FieldOffset(g_cManagers, "_kingdom");
        if (!s_off_mgrKingdom) s_off_mgrKingdom = FieldOffset(g_cManagers, "<kingdom>k__BackingField");

        s_off_mgrDirector = FieldOffset(g_cManagers, "director");
        if (!s_off_mgrDirector) s_off_mgrDirector = FieldOffset(g_cManagers, "_director");
        if (!s_off_mgrDirector) s_off_mgrDirector = FieldOffset(g_cManagers, "<director>k__BackingField");

        s_off_mgrGame     = FieldOffset(g_cManagers, "game");
        if (!s_off_mgrGame) s_off_mgrGame = FieldOffset(g_cManagers, "_game");
        if (!s_off_mgrGame) s_off_mgrGame = FieldOffset(g_cManagers, "<game>k__BackingField");

        s_off_mgrWorld    = FieldOffset(g_cManagers, "world");
        if (!s_off_mgrWorld) s_off_mgrWorld = FieldOffset(g_cManagers, "_world");
        if (!s_off_mgrWorld) s_off_mgrWorld = FieldOffset(g_cManagers, "<world>k__BackingField");
    }

    // Kingdom demographic lists & bounds
    void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
    if (cKingdom) {
        g_mi_k_get_ArcherCount = FindMethod(cKingdom, "get_ArcherCount", 0);
        g_mi_k_get_KnightCount = FindMethod(cKingdom, "get_KnightCount", 0);
        g_mi_k_get_Workers     = FindMethod(cKingdom, "get_Workers", 0);
        g_mi_k_get_Farmers     = FindMethod(cKingdom, "get_Farmers", 0);
        g_mi_k_get_Beggars     = FindMethod(cKingdom, "get_Beggars", 0);
        g_mi_k_get_Pikemen     = FindMethod(cKingdom, "get_Pikemen", 0);
        g_mi_k_get_Berserkers  = FindMethod(cKingdom, "get_Berserkers", 0);
        g_mi_k_get_Javelins    = FindMethod(cKingdom, "get_JavelinThrowers", 0);
        g_mi_k_get_JavelinCount= FindMethod(cKingdom, "get_JavelinThrowerCount", 0);

        s_off_kArchers   = FieldOffset(cKingdom, "_archers");
        if (!s_off_kArchers) s_off_kArchers = FieldOffset(cKingdom, "archers");
        s_off_kWorkers   = FieldOffset(cKingdom, "_workers");
        if (!s_off_kWorkers) s_off_kWorkers = FieldOffset(cKingdom, "workers");
        s_off_kKnights   = FieldOffset(cKingdom, "_knights");
        if (!s_off_kKnights) s_off_kKnights = FieldOffset(cKingdom, "knights");
        s_off_kBeggars   = FieldOffset(cKingdom, "_beggars");
        if (!s_off_kBeggars) s_off_kBeggars = FieldOffset(cKingdom, "beggars");
        s_off_kFarmers   = FieldOffset(cKingdom, "_farmers");
        if (!s_off_kFarmers) s_off_kFarmers = FieldOffset(cKingdom, "farmers");
        s_off_kPikemen   = FieldOffset(cKingdom, "_pikemen");
        if (!s_off_kPikemen) s_off_kPikemen = FieldOffset(cKingdom, "pikemen");
        s_off_kBerserkers = FieldOffset(cKingdom, "_berserkers");
        if (!s_off_kBerserkers) s_off_kBerserkers = FieldOffset(cKingdom, "berserkers");
        s_off_kJavelins = FieldOffset(cKingdom, "_javelinThrowers");
        if (!s_off_kJavelins) s_off_kJavelins = FieldOffset(cKingdom, "javelinThrowers");
        s_off_kOuterWall = FieldOffset(cKingdom, "outerWall");
        s_off_kIntactWall= FieldOffset(cKingdom, "intactWall");
        s_off_kCastle    = FieldOffset(cKingdom, "<castle>k__BackingField");
        if (!s_off_kCastle) s_off_kCastle = FieldOffset(cKingdom, "castle");
        s_off_kCampfirePos = FieldOffset(cKingdom, "campfirePosition");
        s_off_kBanker    = FieldOffset(cKingdom, "banker");
        if (!s_off_kBanker) s_off_kBanker = FieldOffset(cKingdom, "<banker>k__BackingField");
        s_off_kWalls     = FieldOffset(cKingdom, "_walls");
        if (!s_off_kWalls) s_off_kWalls = FieldOffset(cKingdom, "walls");
        s_off_kFarmHouses = FieldOffset(cKingdom, "_farmHouses");
        if (!s_off_kFarmHouses) s_off_kFarmHouses = FieldOffset(cKingdom, "farmHouses");
        s_off_kSpawnedSteeds = FieldOffset(cKingdom, "spawnedSteeds");
    }

    void* cKnight = FindClass("Assembly-CSharp", "", "Knight");
    if (cKnight) {
        s_off_kWasPromoted = FieldOffset(cKnight, "_wasPromoted");
        s_off_kRank        = FieldOffset(cKnight, "rank");
    }

    void* cCastle = FindClass("Assembly-CSharp", "", "Castle");
    if (cCastle) {
        s_off_castleCoinCount = FieldOffset(cCastle, "_currentCoinCount");
        if (!s_off_castleCoinCount) s_off_castleCoinCount = FieldOffset(cCastle, "currentCoinCount");
    }

    void* cBanker = FindClass("Assembly-CSharp", "", "Banker");
    if (cBanker) {
        s_off_bankerStashed = FieldOffset(cBanker, "_stashedCoins");
        if (!s_off_bankerStashed) s_off_bankerStashed = FieldOffset(cBanker, "stashedCoins");
    }

    // Director days & seasons
    g_cDirector = FindClass("Assembly-CSharp", "", "Director");
    if (g_cDirector) {
        g_mi_get_TotalDaysInReign  = FindMethod(g_cDirector, "get_TotalDaysInReign", 0);
        g_mi_get_CurrentIslandDays = FindMethod(g_cDirector, "get_CurrentIslandDays", 0);
        g_mi_get_CurrentSeason     = FindMethod(g_cDirector, "get_CurrentSeason", 0);

        s_off_totalDaysInReign   = FieldOffset(g_cDirector, "_totalDaysInReign");
        if (!s_off_totalDaysInReign) s_off_totalDaysInReign = FieldOffset(g_cDirector, "totalDaysInReign");
        if (!s_off_totalDaysInReign) s_off_totalDaysInReign = FieldOffset(g_cDirector, "<TotalDaysInReign>k__BackingField");

        s_off_currentIslandDays  = FieldOffset(g_cDirector, "_currentIslandDays");
        if (!s_off_currentIslandDays) s_off_currentIslandDays = FieldOffset(g_cDirector, "currentIslandDays");
        if (!s_off_currentIslandDays) s_off_currentIslandDays = FieldOffset(g_cDirector, "<CurrentIslandDays>k__BackingField");

        s_off_currentTime        = FieldOffset(g_cDirector, "_currentTime");
        if (!s_off_currentTime) s_off_currentTime = FieldOffset(g_cDirector, "currentTime");
    }

    // Game land index
    g_cGame = FindClass("Assembly-CSharp", "", "Game");
    if (g_cGame) {
        g_mi_get_currentLand = FindMethod(g_cGame, "get_currentLand", 0);
        s_off_currentLand = FieldOffset(g_cGame, "currentLand");
        if (!s_off_currentLand) s_off_currentLand = FieldOffset(g_cGame, "_currentLand");
        if (!s_off_currentLand) s_off_currentLand = FieldOffset(g_cGame, "<currentLand>k__BackingField");
    }

    // Wallet properties
    g_cWallet = FindClass("Assembly-CSharp", "", "Wallet");
    if (g_cWallet) {
        g_mi_wallet_get_Coins = FindMethod(g_cWallet, "get_Coins", 0);
        g_mi_wallet_get_Gems  = FindMethod(g_cWallet, "get_Gems", 0);
        g_mi_wallet_get_TotalCapacity = FindMethod(g_cWallet, "get_TotalCapacity", 0);

        s_off_walletCoins = FieldOffset(g_cWallet, "coins");
        if (!s_off_walletCoins) s_off_walletCoins = FieldOffset(g_cWallet, "_coins");
        if (!s_off_walletCoins) s_off_walletCoins = FieldOffset(g_cWallet, "<Coins>k__BackingField");

        s_off_walletGems = FieldOffset(g_cWallet, "gems");
        if (!s_off_walletGems) s_off_walletGems = FieldOffset(g_cWallet, "_gems");
        if (!s_off_walletGems) s_off_walletGems = FieldOffset(g_cWallet, "<Gems>k__BackingField");

        s_off_walletCapacity = FieldOffset(g_cWallet, "<TotalCapacity>k__BackingField");
        if (!s_off_walletCapacity) s_off_walletCapacity = FieldOffset(g_cWallet, "TotalCapacity");
        if (!s_off_walletCapacity) s_off_walletCapacity = FieldOffset(g_cWallet, "_totalCapacity");
        if (!s_off_walletCapacity) s_off_walletCapacity = FieldOffset(g_cWallet, "capacity");
    }

    void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
    if (cPlayer) {
        g_mi_player_get_steed = FindMethod(cPlayer, "get_steed", 0);
        s_off_playerWallet = FieldOffset(cPlayer, "<wallet>k__BackingField");
        if (!s_off_playerWallet) s_off_playerWallet = FieldOffset(cPlayer, "_wallet");
        if (!s_off_playerWallet) s_off_playerWallet = FieldOffset(cPlayer, "wallet");
        s_off_playerSteed = FieldOffset(cPlayer, "_steed");
        if (!s_off_playerSteed) s_off_playerSteed = FieldOffset(cPlayer, "<steed>k__BackingField");
        if (!s_off_playerSteed) s_off_playerSteed = FieldOffset(cPlayer, "steed");
    }

    void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
    if (cSteed) {
        g_mi_steed_get_Stamina   = FindMethod(cSteed, "get_Stamina", 0);
        g_mi_steed_get_WellFed   = FindMethod(cSteed, "get_WellFedTimer", 0);
        g_mi_steed_get_Tired     = FindMethod(cSteed, "get_TiredTime", 0);
        g_mi_steed_get_IsTired   = FindMethod(cSteed, "get_IsTired", 0);
        g_mi_steed_get_steedType = FindMethod(cSteed, "get_steedType", 0);
        if (!g_mi_steed_get_steedType) g_mi_steed_get_steedType = FindMethod(cSteed, "get_SteedType", 0);

        s_off_steedStamina = FieldOffset(cSteed, "<Stamina>k__BackingField");
        if (!s_off_steedStamina) s_off_steedStamina = FieldOffset(cSteed, "stamina");
        if (!s_off_steedStamina) s_off_steedStamina = FieldOffset(cSteed, "_stamina");

        s_off_steedWellFed = FieldOffset(cSteed, "<WellFedTimer>k__BackingField");
        if (!s_off_steedWellFed) s_off_steedWellFed = FieldOffset(cSteed, "wellFedTime");
        if (!s_off_steedWellFed) s_off_steedWellFed = FieldOffset(cSteed, "_wellFedTimer");

        s_off_steedTired = FieldOffset(cSteed, "_tiredTimer");
        if (!s_off_steedTired) s_off_steedTired = FieldOffset(cSteed, "tiredTime");
        if (!s_off_steedTired) s_off_steedTired = FieldOffset(cSteed, "<TiredTime>k__BackingField");

        s_off_steedType = FieldOffset(cSteed, "steedType");
        if (!s_off_steedType) s_off_steedType = FieldOffset(cSteed, "_steedType");
        if (!s_off_steedType) s_off_steedType = FieldOffset(cSteed, "<steedType>k__BackingField");
    }

    void* cTime = FindClass("UnityEngine.CoreModule", "UnityEngine", "Time");
    if (cTime) {
        g_mi_Time_get_time = FindMethod(cTime, "get_time", 0);
    }

    // POI types
    g_typeWall       = GetTypeObj("Wall");
    g_typeCastle     = GetTypeObj("Castle");
    g_typeCamp       = GetTypeObj("BeggarCamp");
    g_typeMerchantSpawner = GetTypeObj("MerchantSpawner");
    g_typePortal     = GetTypeObj("Portal");
    g_typeEnemy      = GetTypeObj("Enemy");
    g_typeChest      = GetTypeObj("Chest");
    if (!g_typeChest) g_typeChest = GetTypeObj("PayableChest");
    g_typeBoat       = GetTypeObj("Boat");
    g_typeWharf      = GetTypeObj("Wharf");
    g_typeStatue     = GetTypeObj("Statue");
    g_typeCabin      = GetTypeObj("Cabin");
    g_typeSteedSpawn = GetTypeObj("SteedSpawn");
    g_typeSteed      = GetTypeObj("Steed");
    g_typeFarmhouse  = GetTypeObj("Farmhouse");
    g_typeMine       = GetTypeObj("Mine");
    g_typeQuarry     = GetTypeObj("Quarry");
    g_typeCampfire   = GetTypeObj("Campfire");
    g_typeCitizenHouse = GetTypeObj("CitizenHousePayable");
    g_typeFarmland   = GetTypeObj("Farmland");
    g_typeMtOlympusStatue = GetTypeObj("MtOlympusStatue");
    g_typeTimedStatue= GetTypeObj("TimedStatue");
    g_typeTimeStatue = GetTypeObj("TimeStatue");
    g_typeCrownStatue= GetTypeObj("PayableCrownStatue");
    g_typeRulerStatue= GetTypeObj("UnlockNewRulerStatue");
    g_typeThorStatue = GetTypeObj("ThorPuzzleStatue");
    g_typeMasonShrine= GetTypeObj("MasonShrine");
    g_typeEraUpgrade = GetTypeObj("EraUpgradeBuilding");
    g_typeForge      = GetTypeObj("PayableForge");
    g_typeGemChest   = GetTypeObj("PayableGemChest");

    void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
    if (cObj) {
        g_mi_GetName = FindMethod(cObj, "get_name", 0);
        if (g_mi_GetName) g_fn_GetName = (t_GetName)MethodPtr(g_mi_GetName);
    }

    // Install event-driven UnitCacheManager & building hooks in one MinHook batch (1 thread suspend instead of 9!)
    BeginHookBatch();
    void* cPeasant = FindClass("Assembly-CSharp", "", "Peasant");
    if (cPeasant) {
        HookMethod(cPeasant, "OnEnable", 0, (void*)hk_PeasantOnEnable, (void**)&o_PeasantOnEnable);
        HookMethod(cPeasant, "OnDisable", 0, (void*)hk_PeasantOnDisable, (void**)&o_PeasantOnDisable);
    }
    void* cNinja = FindClass("Assembly-CSharp", "", "Ninja");
    if (cNinja) {
        HookMethod(cNinja, "OnEnable", 0, (void*)hk_NinjaOnEnable, (void**)&o_NinjaOnEnable);
        HookMethod(cNinja, "OnDisable", 0, (void*)hk_NinjaOnDisable, (void**)&o_NinjaOnDisable);
    }

    // Install event-driven construction & building hooks for immediate Top Island Map updates
    void* cCBC = FindClass("Assembly-CSharp", "", "ConstructionBuildingComponent");
    if (cCBC) {
        HookMethod(cCBC, "ConstructionComplete", 1, (void*)hk_CBCComplete, (void**)&o_CBCComplete);
    }
    if (cKingdom) {
        HookMethod(cKingdom, "AddWall", 1, (void*)hk_KAddWall, (void**)&o_KAddWall);
        HookMethod(cKingdom, "AddFarmhouse", 1, (void*)hk_KAddFarmhouse, (void**)&o_KAddFarmhouse);
        HookMethod(cKingdom, "AddFarmland", 1, (void*)hk_KAddFarmland, (void**)&o_KAddFarmland);
    }
    void* cBC = FindClass("Assembly-CSharp", "", "BeggarCamp");
    if (cBC) {
        HookMethod(cBC, "SpawnCitizenHouse", 0, (void*)hk_BCSpawnHouse, (void**)&o_BCSpawnHouse);
    }
    EndHookBatch();

    s_readerInited.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&s_readerInitLock);
}

static void* GetManagersInstance() {
    if (!g_cManagers) g_cManagers = FindClass("Assembly-CSharp", "", "Managers");
    if (!g_cManagers) return nullptr;
    if (!g_mi_Managers_get_Inst) g_mi_Managers_get_Inst = FindMethod(g_cManagers, "get_Inst", 0);
    if (!g_mi_Managers_get_Inst) return nullptr;
    typedef void* (*t_get_Inst)(const void*);
    void* mgr = ((t_get_Inst)MethodPtr(g_mi_Managers_get_Inst))(g_mi_Managers_get_Inst);
    if (mgr) return mgr;
    return il2cpp_runtime_invoke(g_mi_Managers_get_Inst, nullptr, nullptr, nullptr);
}

// Universal collection counter for HashSet<T>, List<T>, and ICollection<T> (with cached MethodInfo per class)
static int GetCollectionCount(void* col) {
    if (!col) return 0;
    void* klass = *(void**)col;
    if (klass) {
        static std::unordered_map<void*, void*> s_countMethodCache;
        void* mi_getCount = nullptr;
        auto it = s_countMethodCache.find(klass);
        if (it != s_countMethodCache.end()) {
            mi_getCount = it->second;
        } else {
            mi_getCount = FindMethod(klass, "get_Count", 0);
            s_countMethodCache[klass] = mi_getCount;
        }
        if (mi_getCount) {
            typedef int (*t_getCount)(void*, const void*);
            void* pFn = MethodPtr(mi_getCount);
            if (pFn) {
                int cnt = ((t_getCount)pFn)(col, mi_getCount);
                if (cnt >= 0 && cnt < 100000) return cnt;
            }
        }
    }
    // HashSet<T> in IL2CPP 64-bit: 0x10 = _buckets, 0x18 = _slots, 0x20 = _count
    int count20 = *(int*)((char*)col + 0x20);
    if (count20 >= 0 && count20 < 100000) return count20;

    // List<T> in IL2CPP 64-bit: 0x10 = _items, 0x18 = _size
    int size18 = *(int*)((char*)col + 0x18);
    if (size18 >= 0 && size18 < 100000) return size18;

    return 0;
}

static void* GetKingdom(void* mgr) {
    if (!mgr) return nullptr;
    if (g_mi_mgr_get_Kingdom) {
        typedef void* (*t_fn)(void*, const void*);
        void* k = ((t_fn)MethodPtr(g_mi_mgr_get_Kingdom))(mgr, g_mi_mgr_get_Kingdom);
        if (k) return k;
    }
    if (s_off_mgrKingdom) return GetField<void*>(mgr, s_off_mgrKingdom);
    return nullptr;
}

static void* GetDirector(void* mgr) {
    if (!mgr) return nullptr;
    if (g_mi_mgr_get_Director) {
        typedef void* (*t_fn)(void*, const void*);
        void* d = ((t_fn)MethodPtr(g_mi_mgr_get_Director))(mgr, g_mi_mgr_get_Director);
        if (d) return d;
    }
    if (s_off_mgrDirector) return GetField<void*>(mgr, s_off_mgrDirector);
    return nullptr;
}

static void* GetGame(void* mgr) {
    if (!mgr) return nullptr;
    if (g_mi_mgr_get_Game) {
        typedef void* (*t_fn)(void*, const void*);
        void* g = ((t_fn)MethodPtr(g_mi_mgr_get_Game))(mgr, g_mi_mgr_get_Game);
        if (g) return g;
    }
    if (s_off_mgrGame) return GetField<void*>(mgr, s_off_mgrGame);
    return nullptr;
}

Vector3 GetObjPos(void* comp) {
    if (!IsUnityObjectAlive(comp) || !fn_get_transform || !fn_get_position) return { 0.0f, 0.0f, 0.0f };
    void* tr = fn_get_transform(comp, mi_get_transform);
    if (!IsUnityObjectAlive(tr)) return { 0.0f, 0.0f, 0.0f };
    return fn_get_position(tr, mi_get_position);
}

struct MountLocaleEntry {
    const char* key;
    const char* en;
    const char* zh;
    const char* ko;
};

static MountLocaleEntry ResolveSteedLocale(void* steed) {
    if (!steed) return { "horse", "Default Horse", "基础马", "기본 말" };

    int stType = -1;
    if (g_mi_steed_get_steedType && MethodPtr(g_mi_steed_get_steedType)) {
        typedef int (*t_get_type)(void*, const void*);
        stType = ((t_get_type)MethodPtr(g_mi_steed_get_steedType))(steed, g_mi_steed_get_steedType);
    } else if (s_off_steedType) {
        stType = GetField<int>(steed, s_off_steedType);
    }

    switch (stType) {
        case 0:  return { "bear",        "Great Bear",        "巨熊",       "큰 곰" };
        case 1:
        case 18: return { "griffin",     "Griffin",           "狮鹫",       "그리폰" };
        case 2:  return { "lizard",      "Lizard",            "烈火蜥蜴",   "불도마뱀" };
        case 3:
        case 23:
        case 28: return { "reindeer",    "Reindeer",          "驯鹿",       "순록" };
        case 4:  return { "undeadhorse", "Undead Steed",      "亡灵战马",   "언데드 말" };
        case 5:
        case 20: return { "stag",        "Great Stag",        "巨角雄鹿",   "숫사슴" };
        case 6:  return { "unicorn",     "Unicorn",           "独角兽",     "유니콘" };
        case 7:
        case 19: return { "warhorse",    "Warhorse",          "重装战马",   "군마" };
        case 8:
        case 9:  return { "horse",       "Default Horse",     "基础马",     "기본 말" };
        case 10: return { "horse",       "Stamina Horse",     "耐力马",     "지구력 말" };
        case 11: return { "horse",       "Burst Horse",       "爆发冲刺马", "돌진 말" };
        case 12: return { "horse",       "Swift Horse",       "快马",       "빠른 말" };
        case 13:
        case 17: return { "wolf",        "Dire Wolf",         "凶狼",       "다이어 울프" };
        case 14: return { "beetle",      "Stag Beetle",       "巨型甲虫",   "거대 딱정벌레" };
        case 15: return { "golem",       "Golem",             "岩石魔像",   "골렘" };
        case 16: return { "gamigin",     "Gamigin",           "加米基灵鹿", "가미긴" };
        case 21: return { "goldenboar",  "Golden Boar",       "金鬃野猪",   "황금 멧돼지" };
        case 22: return { "sleipnir",    "Sleipnir",          "八足天马",   "슬레이프니르" };
        case 24: return { "catcart",     "Cat Cart",          "芙蕾雅猫车", "고양이 마차" };
        case 25:
        case 27: return { "kelpie",      "Kelpie",            "水怪凯尔派", "켈피" };
        case 26: return { "daynight",    "Day & Night Horse", "昼夜黑白马", "낮과 밤의 말" };
        case 29: return { "hippocampus", "Hippocampus",       "海马神兽",   "히포캄포스" };
        case 30: return { "cerberus",    "Cerberus",          "冥界三头犬", "케르베로스" };
        case 31: return { "spider",      "Spider",            "暗影巨蛛",   "거미" };
        case 32:
        case 33: return { "chariot",     "Sun Chariot",       "太阳神战车", "태양 전차" };
        case 34: return { "pegasus",     "Pegasus",           "天马珀伽索斯", "페가수스" };
        case 35: return { "donkey",      "Donkey",            "点金毛驴",   "미다스 당나귀" };
        case 36: return { "hound",       "Molossian Hound",   "莫洛苏斯战犬", "몰로소스 견" };
        case 37: return { "chimera",     "Chimera",           "奇美拉",     "키메라" };
        case 38: return { "rainbow",     "Rainbow Pony",      "彩虹小马",   "무지개 포니" };
        case 39: return { "camel",       "Camel",             "骆驼",       "낙타" };
        case 40: return { "crocodile",   "Crocodile",         "尼罗鳄",     "악어" };
        case 41: return { "blackcat",    "Black Cat",         "神殿黑猫",   "검은 고양이" };
        case 42: return { "scarab",      "Scarab",            "圣甲虫",     "스카라베" };
        case 43: return { "scorpion",    "Scorpion",          "巨蝎",       "전갈" };
        case 44: return { "egyptchariot","Egypt Chariot",     "埃及战车",   "이집트 전차" };
        case 45: return { "skeletonhorse","Skeleton Horse",   "骷髅战马",   "해골 말" };
        default: break;
    }

    // Fallback to GameObject name if steedType was -1 (INVALID)
    void* sGo = fn_get_gameObject ? fn_get_gameObject(steed, mi_get_gameObject) : nullptr;
    if (sGo && g_fn_GetName && g_mi_GetName) {
        void* str = g_fn_GetName(sGo, g_mi_GetName);
        if (str) {
            const wchar_t* wstr = (const wchar_t*)((char*)str + 0x14);
            int slen = *(int*)((char*)str + 0x10);
            if (slen > 0 && slen < 128) {
                std::string rawName;
                rawName.reserve(slen);
                for (int k = 0; k < slen; k++) rawName += (char)wstr[k];

                if (rawName.find("Horse Stamina") != std::string::npos || rawName.find("HorseStamina") != std::string::npos) return { "horse", "Stamina Horse", "耐力马", "지구력 말" };
                if (rawName.find("Horse Fast") != std::string::npos || rawName.find("HorseFast") != std::string::npos) return { "horse", "Swift Horse", "快马", "빠른 말" };
                if (rawName.find("Horse Burst") != std::string::npos || rawName.find("HorseBurst") != std::string::npos) return { "horse", "Burst Horse", "爆发冲刺马", "돌진 말" };
                if (rawName.find("DayNight") != std::string::npos) return { "daynight", "Day & Night Horse", "昼夜黑白马", "낮과 밤의 말" };
                if (rawName.find("Skeleton Horse") != std::string::npos || rawName.find("SkeletonHorse") != std::string::npos) return { "skeletonhorse", "Skeleton Horse", "骷髅战马", "해골 말" };
                if (rawName.find("Spooky") != std::string::npos || rawName.find("Undead") != std::string::npos) return { "undeadhorse", "Undead Steed", "亡灵战马", "언데드 말" };
                if (rawName.find("Warhorse") != std::string::npos) return { "warhorse", "Warhorse", "重装战马", "군마" };
                if (rawName.find("Griffin") != std::string::npos) return { "griffin", "Griffin", "狮鹫", "그리폰" };
                if (rawName.find("Bear") != std::string::npos) return { "bear", "Great Bear", "巨熊", "큰 곰" };
                if (rawName.find("Beetle") != std::string::npos) return { "beetle", "Stag Beetle", "巨型甲虫", "거대 딱정벌레" };
                if (rawName.find("Stag") != std::string::npos || rawName.find("Deer") != std::string::npos) return { "stag", "Great Stag", "巨角雄鹿", "숫사슴" };
                if (rawName.find("Lizard") != std::string::npos) return { "lizard", "Lizard", "烈火蜥蜴", "불도마뱀" };
                if (rawName.find("Unicorn") != std::string::npos) return { "unicorn", "Unicorn", "独角兽", "유니콘" };
                if (rawName.find("Wolf") != std::string::npos || rawName.find("Fenrir") != std::string::npos) return { "wolf", "Dire Wolf", "凶狼", "다이어 울프" };
                if (rawName.find("Sleipnir") != std::string::npos) return { "sleipnir", "Sleipnir", "八足天马", "슬레이프니르" };
                if (rawName.find("Kelpie") != std::string::npos) return { "kelpie", "Kelpie", "水怪凯尔派", "켈피" };
                if (rawName.find("Boar") != std::string::npos || rawName.find("Gullinbursti") != std::string::npos) return { "goldenboar", "Golden Boar", "金鬃野猪", "황금 멧돼지" };
                if (rawName.find("Catcart") != std::string::npos || rawName.find("CatCart") != std::string::npos) return { "catcart", "Cat Cart", "芙蕾雅猫车", "고양이 마차" };
                if (rawName.find("BlackCat") != std::string::npos || rawName.find("LargeBlackCat") != std::string::npos) return { "blackcat", "Black Cat", "神殿黑猫", "검은 고양이" };
                if (rawName.find("Camel") != std::string::npos) return { "camel", "Camel", "骆驼", "낙타" };
                if (rawName.find("Crocodile") != std::string::npos) return { "crocodile", "Crocodile", "尼罗鳄", "악어" };
                if (rawName.find("Scarab") != std::string::npos) return { "scarab", "Scarab", "圣甲虫", "스카라베" };
                if (rawName.find("Scorpion") != std::string::npos) return { "scorpion", "Scorpion", "巨蝎", "전갈" };
                if (rawName.find("Chariot Egypt") != std::string::npos || rawName.find("ChariotEgypt") != std::string::npos) return { "egyptchariot", "Egypt Chariot", "埃及战车", "이집트 전차" };
                if (rawName.find("Cerberus") != std::string::npos) return { "cerberus", "Cerberus", "冥界三头犬", "케르베로스" };
                if (rawName.find("Pegasus") != std::string::npos) return { "pegasus", "Pegasus", "天马珀伽索斯", "페가수스" };
                if (rawName.find("Chimera") != std::string::npos) return { "chimera", "Chimera", "奇美拉", "키메라" };
                if (rawName.find("Donkey") != std::string::npos) return { "donkey", "Donkey", "点金毛驴", "미다스 당나귀" };
                if (rawName.find("Hippocampus") != std::string::npos) return { "hippocampus", "Hippocampus", "海马神兽", "히포캄포스" };
                if (rawName.find("Hound") != std::string::npos) return { "hound", "Molossian Hound", "莫洛苏斯战犬", "몰로소스 견" };
                if (rawName.find("Spider") != std::string::npos) return { "spider", "Spider", "暗影巨蛛", "거미" };
                if (rawName.find("Golem") != std::string::npos) return { "golem", "Golem", "岩石魔像", "골렘" };
                if (rawName.find("Gamigin") != std::string::npos || rawName.find("Bloodstained") != std::string::npos) return { "gamigin", "Gamigin", "加米基灵鹿", "가미긴" };
                if (rawName.find("Rainbow") != std::string::npos || rawName.find("Pony") != std::string::npos) return { "rainbow", "Rainbow Pony", "彩虹小马", "무지개 포니" };
                if (rawName.find("Reindeer") != std::string::npos) return { "reindeer", "Reindeer", "驯鹿", "순록" };
                if (rawName.find("Chariot") != std::string::npos) return { "chariot", "Sun Chariot", "太阳神战车", "태양 전차" };
            }
        }
    }
    return { "horse", "Default Horse", "基础马", "기본 말" };
}

static int s_cachedNinjaCount = 0;
static int s_cachedPeasantCount = 0;
static DWORD s_lastSpecialUnitCheck = 0;
static int s_lastSpecialUnitIsland = -1;

static void SeedUnitCacheIfNeeded(int currentIsland) {
    if (currentIsland == s_unitCacheSeededIsland && s_unitCacheSeededIsland != -1) return;
    s_unitCacheSeededIsland = currentIsland;

    static void* s_typePeasant = nullptr;
    static void* s_typeNinja = nullptr;
    if (!s_typePeasant) s_typePeasant = GetTypeObj("Peasant");
    if (!s_typeNinja)   s_typeNinja   = GetTypeObj("Ninja");

    std::unordered_set<void*> newPeasants;
    std::unordered_set<void*> newNinjas;

    if (s_typePeasant && fn_FindAll) {
        void* pArr = fn_FindAll(s_typePeasant, mi_FindAll);
        if (pArr) {
            unsigned pTotal = il2cpp_array_length(pArr);
            void** pItems = (void**)((char*)pArr + 0x20);
            for (unsigned i = 0; i < pTotal; i++) {
                if (pItems[i] && IsUnityObjectAlive(pItems[i])) {
                    newPeasants.insert(pItems[i]);
                }
            }
        }
    }

    if (GetActiveBiomeIndex() == 1 && s_typeNinja && fn_FindAll) {
        void* nArr = fn_FindAll(s_typeNinja, mi_FindAll);
        if (nArr) {
            unsigned nTotal = il2cpp_array_length(nArr);
            void** nItems = (void**)((char*)nArr + 0x20);
            for (unsigned i = 0; i < nTotal; i++) {
                if (nItems[i] && IsUnityObjectAlive(nItems[i])) {
                    newNinjas.insert(nItems[i]);
                }
            }
        }
    }

    AcquireSRWLockExclusive(&s_unitCacheLock);
    for (void* p : newPeasants) s_livePeasants.insert(p);
    for (void* n : newNinjas)   s_liveNinjas.insert(n);
    ReleaseSRWLockExclusive(&s_unitCacheLock);
}

void GetActivePeasants(std::vector<void*>& outPeasants) {
    outPeasants.clear();
    InitMonitorReader();
    int curIsland = 1;
    AcquireSRWLockShared(&s_snapshotLock);
    if (s_cachedSnapshot.island > 0) curIsland = s_cachedSnapshot.island;
    ReleaseSRWLockShared(&s_snapshotLock);
    SeedUnitCacheIfNeeded(curIsland);

    AcquireSRWLockExclusive(&s_unitCacheLock);
    for (auto it = s_livePeasants.begin(); it != s_livePeasants.end(); ) {
        void* p = *it;
        if (!p || !IsUnityObjectAlive(p)) {
            it = s_livePeasants.erase(it);
            continue;
        }
        void* go = fn_get_gameObject ? fn_get_gameObject(p, mi_get_gameObject) : nullptr;
        if (!go || !IsUnityObjectAlive(go) || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) {
            it = s_livePeasants.erase(it);
            continue;
        }
        outPeasants.push_back(p);
        ++it;
    }
    ReleaseSRWLockExclusive(&s_unitCacheLock);
}

void InvalidateMonitorCensus() {
    s_lastSpecialUnitCheck = 0;
}

void UpdateMonitorData() {
    if (g_isExiting || !g_isGamePlaying) {
        AcquireSRWLockExclusive(&s_snapshotLock);
        s_cachedSnapshot.playing = false;
        s_cachedSnapshot.bankCoins = 0;
        s_cachedSnapshot.bankUnlocked = false;
        s_cachedSnapshot.hasCastleX = false;
        s_cachedSnapshot.castleX = 0.0f;
        ReleaseSRWLockExclusive(&s_snapshotLock);
        return;
    }

    EnsureAttached();
    InitMonitorReader();

    static DWORD s_lastFastTick = 0;
    static DWORD s_lastPoiTick = 0;
    static bool  s_staticPoisCachedForIsland = false;
    static PointList s_staticIslandPois;
    static std::unordered_map<void*, std::vector<void*>> s_cachedDynamicEntities;
    static float s_staticMinX = 0.0f;
    static float s_staticMaxX = 0.0f;
    DWORD now = GetTickCount();

    // Throttle fast tick to 250ms (4x per second is plenty for UI radar and saves 75% CPU, unless invalidated)
    if (s_lastSpecialUnitCheck != 0 && now - s_lastFastTick < 250) return;
    s_lastFastTick = now;

    void* player = GetCurrentPlayer();
    if (!player) return;

    extern bool g_mapVisible, g_menuVisible, g_showMonitorHud;
    bool uiWantsMapOrRadar = ((g_mapVisible && g_config.enableMinimap) || (g_menuVisible && GetActiveTab() == TAB_IDX_MONITOR));
    bool uiNeedsSnapshot = uiWantsMapOrRadar || g_showMonitorHud || g_config.showTopBarHud;
    if (!uiNeedsSnapshot) return;

    MonitorSnapshot snap;
    snap.playing = true;

    // ── 1. Read Live Player Position, Wallet, & Steed ─────────────────────────
    Vector3 playerPos = GetObjPos(player);
    snap.player.id = 0;
    snap.player.x = playerPos.x;
    snap.player.y = playerPos.y;

    void* wallet = GetPlayerWallet();
    if (!wallet && s_off_playerWallet) {
        wallet = GetField<void*>(player, s_off_playerWallet);
    }
    if (wallet) {
        if (g_mi_wallet_get_Coins) {
            typedef int (*t_get_Coins)(void*, const void*);
            snap.player.coins = ((t_get_Coins)MethodPtr(g_mi_wallet_get_Coins))(wallet, g_mi_wallet_get_Coins);
        } else if (s_off_walletCoins) {
            snap.player.coins = *(int*)((char*)wallet + s_off_walletCoins);
        }
        if (g_mi_wallet_get_Gems) {
            typedef int (*t_get_Gems)(void*, const void*);
            snap.player.gems = ((t_get_Gems)MethodPtr(g_mi_wallet_get_Gems))(wallet, g_mi_wallet_get_Gems);
        } else if (s_off_walletGems) {
            snap.player.gems = *(int*)((char*)wallet + s_off_walletGems);
        }
        if (g_config.bigBag) {
            int want = g_config.bigBagCapacity;
            if (want < 50) want = 50;
            if (want > 1000) want = 1000;
            snap.player.bagTotal = want;
        } else {
            snap.player.bagTotal = 42;
        }
    }

    void* steed = nullptr;
    if (g_mi_player_get_steed) {
        typedef void* (*t_get_st)(void*, const void*);
        steed = ((t_get_st)MethodPtr(g_mi_player_get_steed))(player, g_mi_player_get_steed);
    }
    if (!steed && s_off_playerSteed) {
        steed = GetField<void*>(player, s_off_playerSteed);
    }
    if (steed) {
        if (g_mi_steed_get_Stamina) {
            typedef float (*t_get_s)(void*, const void*);
            float stam = ((t_get_s)MethodPtr(g_mi_steed_get_Stamina))(steed, g_mi_steed_get_Stamina);
            if (stam > 1.0f) stam /= 100.0f;
            snap.player.stamina = std::clamp(stam, 0.0f, 1.0f);
        } else if (s_off_steedStamina) {
            float stam = GetField<float>(steed, s_off_steedStamina);
            if (stam > 1.0f) stam /= 100.0f;
            snap.player.stamina = std::clamp(stam, 0.0f, 1.0f);
        }
        if (g_mi_steed_get_WellFed) {
            typedef float (*t_get_s)(void*, const void*);
            snap.player.fedTime = std::max(0.0f, ((t_get_s)MethodPtr(g_mi_steed_get_WellFed))(steed, g_mi_steed_get_WellFed));
        } else if (s_off_steedWellFed) {
            snap.player.fedTime = std::max(0.0f, GetField<float>(steed, s_off_steedWellFed));
        }

        bool isTired = false;
        if (g_mi_steed_get_IsTired && MethodPtr(g_mi_steed_get_IsTired)) {
            typedef bool (*t_get_b)(void*, const void*);
            isTired = ((t_get_b)MethodPtr(g_mi_steed_get_IsTired))(steed, g_mi_steed_get_IsTired);
        } else {
            float tiredDeadline = 0.0f;
            if (g_mi_steed_get_Tired && MethodPtr(g_mi_steed_get_Tired)) {
                typedef float (*t_get_s)(void*, const void*);
                tiredDeadline = ((t_get_s)MethodPtr(g_mi_steed_get_Tired))(steed, g_mi_steed_get_Tired);
            } else if (s_off_steedTired) {
                tiredDeadline = GetField<float>(steed, s_off_steedTired);
            }
            float curTime = 0.0f;
            if (g_mi_Time_get_time && MethodPtr(g_mi_Time_get_time)) {
                typedef float (*t_get_t)(const void*);
                curTime = ((t_get_t)MethodPtr(g_mi_Time_get_time))(g_mi_Time_get_time);
            }
            isTired = (tiredDeadline > curTime + 0.01f);
        }
        snap.player.isTired = isTired;

        // Dynamically resolve mount name via shared ResolveSteedLocale(steed)
        static void* s_lastSteedNamePtr = nullptr;
        static int   s_lastSteedTypeVal = -999;
        static const char* s_cachedMountName = nullptr;

        int stType = -1;
        if (g_mi_steed_get_steedType) {
            typedef int (*t_get_type)(void*, const void*);
            stType = ((t_get_type)MethodPtr(g_mi_steed_get_steedType))(steed, g_mi_steed_get_steedType);
        } else if (s_off_steedType) {
            stType = GetField<int>(steed, s_off_steedType);
        }

        if (steed != s_lastSteedNamePtr || stType != s_lastSteedTypeVal || !s_cachedMountName || strcmp(s_cachedMountName, "Steed") == 0) {
            s_lastSteedNamePtr = steed;
            s_lastSteedTypeVal = stType;
            s_cachedMountName = ResolveSteedLocale(steed).en;
            if (!s_cachedMountName) s_cachedMountName = "Default Horse";
        }
        snap.player.mountName = s_cachedMountName;
    }

    // ── 2. Read Reign Day, Island Day, Island Land, and Season Directly ─────────
    void* mgr = GetManagersInstance();
    if (mgr) {
        void* director = GetDirector(mgr);
        if (director) {
            if (g_mi_get_TotalDaysInReign) {
                typedef int (*t_get_Days)(void*, const void*);
                snap.day = ((t_get_Days)MethodPtr(g_mi_get_TotalDaysInReign))(director, g_mi_get_TotalDaysInReign);
            } else if (s_off_totalDaysInReign) {
                snap.day = *(int*)((char*)director + s_off_totalDaysInReign);
            }
            if (g_mi_get_CurrentIslandDays) {
                typedef int (*t_get_IDays)(void*, const void*);
                snap.islandDays = ((t_get_IDays)MethodPtr(g_mi_get_CurrentIslandDays))(director, g_mi_get_CurrentIslandDays);
            } else if (s_off_currentIslandDays) {
                snap.islandDays = *(int*)((char*)director + s_off_currentIslandDays);
            }
            if (g_mi_get_CurrentSeason) {
                typedef int (*t_get_Season)(void*, const void*);
                int sVal = ((t_get_Season)MethodPtr(g_mi_get_CurrentSeason))(director, g_mi_get_CurrentSeason);
                if (sVal == 8) snap.season = SeasonType::Spring;
                else if (sVal == 1) snap.season = SeasonType::Summer;
                else if (sVal == 2) snap.season = SeasonType::Autumn;
                else if (sVal == 4) snap.season = SeasonType::Winter;
                else snap.season = SeasonType::Spring;
            }
            if (s_off_currentTime) {
                float cTime = *(float*)((char*)director + s_off_currentTime);
                if (cTime >= 0.0f && cTime <= 48.0f) {
                    snap.currentTime = fmodf(cTime, 24.0f);
                }
                if (cTime >= 6.0f && cTime < 18.0f) snap.phase = DayPhase::Day;
                else if (cTime >= 18.0f && cTime < 20.0f) snap.phase = DayPhase::Dusk;
                else snap.phase = DayPhase::Night;
            }

            // Compute days until next Blood Moon (Day.DayType.bossDay == 4) once per in-game day (zero per-frame cost)
            static void* s_miGetDayType = nullptr;
            static bool  s_bmMethodInited = false;
            static void* s_lastBmDirector = nullptr;
            static int   s_lastBmDay = -1;
            static int   s_cachedDaysUntilBM = -1;
            if (!s_bmMethodInited) {
                void* cDir = FindClass("Assembly-CSharp", "", "Director");
                if (cDir) s_miGetDayType = FindMethod(cDir, "GetDayTypeForDay", 1);
                s_bmMethodInited = true;
            }
            if (s_miGetDayType && (director != s_lastBmDirector || snap.day != s_lastBmDay)) {
                s_lastBmDirector = director;
                s_lastBmDay = snap.day;
                s_cachedDaysUntilBM = -1;
                typedef int (*t_GetDayType)(void*, int, const void*);
                t_GetDayType fnGetDayType = (t_GetDayType)MethodPtr(s_miGetDayType);
                if (fnGetDayType) {
                    int baseDay = (snap.day > 0) ? snap.day : 1;
                    for (int offset = 0; offset <= 30; ++offset) {
                        if (fnGetDayType(director, baseDay + offset, s_miGetDayType) == 4 /*DayType.bossDay*/) {
                            s_cachedDaysUntilBM = offset;
                            break;
                        }
                    }
                }
            }
            snap.daysUntilBloodMoon = s_cachedDaysUntilBM;
            if (s_cachedDaysUntilBM == 0 && !g_config.bloodMoonDisabled &&
                (snap.phase == DayPhase::Night || snap.phase == DayPhase::Dusk)) {
                snap.phase = DayPhase::BloodMoon;
            }
        }

        void* game = GetGame(mgr);
        if (game) {
            if (g_mi_get_currentLand) {
                typedef int (*t_get_Land)(void*, const void*);
                int land = ((t_get_Land)MethodPtr(g_mi_get_currentLand))(game, g_mi_get_currentLand);
                snap.island = land + 1; // 1-indexed (Island 1..5)
            } else if (s_off_currentLand) {
                int land = *(int*)((char*)game + s_off_currentLand);
                snap.island = land + 1;
            }
        }

        if (snap.day <= 0 && snap.islandDays > 0) snap.day = snap.islandDays;
        if (snap.day <= 0) snap.day = 1;
        if (snap.island <= 0) snap.island = 1;

        // Island switch detection: Invalidate stale POIs, bounds, and clusters when changing islands
        static int s_lastIslandNum = -1;
        static void* s_lastKingdomPtr = nullptr;
        static int s_lastLogDay = -1;
        static int s_lastLogPhase = -1;
        void* kingdom = GetKingdom(mgr);
        if (snap.island != s_lastIslandNum || kingdom != s_lastKingdomPtr) {
            s_lastIslandNum = snap.island;
            s_lastKingdomPtr = kingdom;
            s_lastLogDay = snap.day;
            s_lastLogPhase = (int)snap.phase;
            LogVerbose("WORLD", "Island switch detected: Island %d, Reign Day %d (kingdom=%p)", snap.island, snap.day, kingdom);

            AcquireSRWLockExclusive(&s_snapshotLock);
            s_cachedSnapshot.points = PointList();
            s_cachedSnapshot.leftBound = -300.0f;
            s_cachedSnapshot.rightBound = 300.0f;
            s_cachedSnapshot.castleX = 0.0f;
            s_cachedSnapshot.hasCastleX = false;
            s_cachedSnapshot.bankCoins = 0;
            s_cachedSnapshot.bankUnlocked = false;
            s_cachedSnapshot.standingWalls = 0;
            s_cachedSnapshot.intactPortals = 0;
            ReleaseSRWLockExclusive(&s_snapshotLock);
            s_lastPoiTick = 0; // Force immediate rescan of new island POIs!
            s_staticPoisCachedForIsland = false;
            s_staticIslandPois.clear();
            s_cachedDynamicEntities.clear();
            s_unitCacheSeededIsland = -1;
        } else if (snap.day != s_lastLogDay || (int)snap.phase != s_lastLogPhase) {
            s_lastLogDay = snap.day;
            s_lastLogPhase = (int)snap.phase;
            const char* pName = (snap.phase == DayPhase::Day) ? "Day" :
                                (snap.phase == DayPhase::Dusk) ? "Dusk" :
                                (snap.phase == DayPhase::Night) ? "Night" : "BloodMoon";
            LogVerbose("TIME", "Day %d phase -> %s", snap.day, pName);
        }

        // ── 3. Demographics Census via Direct Kingdom Lists (Zero Scene Traversal) ─
        if (kingdom) {
            snap.bankUnlocked = IsBankUnlocked();
            int rawVault = snap.bankUnlocked ? GetBankVaultCoins() : 0;
            snap.bankCoins = (rawVault >= 0 && rawVault <= 5000000) ? rawVault : 0;

            if (g_mi_k_get_ArcherCount) {
                typedef int (*t_getCnt)(void*, const void*);
                snap.archers = ((t_getCnt)MethodPtr(g_mi_k_get_ArcherCount))(kingdom, g_mi_k_get_ArcherCount);
            } else if (s_off_kArchers) {
                snap.archers = GetCollectionCount(GetField<void*>(kingdom, s_off_kArchers));
            }

            if (g_mi_k_get_KnightCount) {
                typedef int (*t_getCnt)(void*, const void*);
                snap.knights = ((t_getCnt)MethodPtr(g_mi_k_get_KnightCount))(kingdom, g_mi_k_get_KnightCount);
            } else if (s_off_kKnights) {
                snap.knights = GetCollectionCount(GetField<void*>(kingdom, s_off_kKnights));
            }

            // Partition knights into squires (unupgraded) and promoted knights
            int squireCount = 0;
            int promotedCount = 0;
            void* hsKnights = s_off_kKnights ? GetField<void*>(kingdom, s_off_kKnights) : nullptr;
            if (hsKnights) {
                void* hsKlass = *(void**)hsKnights;
                if (hsKlass) {
                    static size_t off_slots = 0;
                    static size_t off_lastIndex = 0;
                    static bool s_knightHsInited = false;
                    if (!s_knightHsInited) {
                        off_slots = FieldOffset(hsKlass, "_slots");
                        off_lastIndex = FieldOffset(hsKlass, "_lastIndex");
                        s_knightHsInited = true;
                    }
                    if (off_slots && off_lastIndex) {
                        void* slotsArr = *(void**)((char*)hsKnights + off_slots);
                        int lastIndex = *(int*)((char*)hsKnights + off_lastIndex);
                        if (slotsArr && lastIndex > 0) {
                            size_t maxLen = *(size_t*)((char*)slotsArr + 0x18);
                            if (lastIndex > (int)maxLen) lastIndex = (int)maxLen;
                            char* slotBase = (char*)slotsArr + 0x20;
                            for (int i = 0; i < lastIndex; i++) {
                                char* slot = slotBase + (i * 16);
                                int hashCode = *(int*)(slot + 0);
                                if (hashCode < 0) continue;
                                void* kObj = *(void**)(slot + 8);
                                if (!IsUnityObjectAlive(kObj)) continue;
                                bool wasPromoted = false;
                                if (s_off_kWasPromoted) wasPromoted = *(bool*)((char*)kObj + s_off_kWasPromoted);
                                else if (s_off_kRank) wasPromoted = (*(int*)((char*)kObj + s_off_kRank) > 0);
                                if (wasPromoted) promotedCount++;
                                else squireCount++;
                            }
                        }
                    }
                }
            }
            if (snap.knights > 0 && squireCount == 0 && promotedCount == 0) {
                squireCount = snap.knights;
            } else if (snap.knights == 0 && (squireCount > 0 || promotedCount > 0)) {
                snap.knights = squireCount + promotedCount;
            }
            snap.squires = squireCount;
            snap.promotedKnights = promotedCount;

            if (s_off_kWorkers) {
                snap.builders = GetCollectionCount(GetField<void*>(kingdom, s_off_kWorkers));
            } else if (g_mi_k_get_Workers) {
                typedef void* (*t_getCol)(void*, const void*);
                snap.builders = GetCollectionCount(((t_getCol)MethodPtr(g_mi_k_get_Workers))(kingdom, g_mi_k_get_Workers));
            }

            if (s_off_kFarmers) {
                snap.farmers = GetCollectionCount(GetField<void*>(kingdom, s_off_kFarmers));
            } else if (g_mi_k_get_Farmers) {
                typedef void* (*t_getCol)(void*, const void*);
                snap.farmers = GetCollectionCount(((t_getCol)MethodPtr(g_mi_k_get_Farmers))(kingdom, g_mi_k_get_Farmers));
            }

            if (s_off_kPikemen) {
                snap.pikemen = GetCollectionCount(GetField<void*>(kingdom, s_off_kPikemen));
            } else if (g_mi_k_get_Pikemen) {
                typedef void* (*t_getCol)(void*, const void*);
                snap.pikemen = GetCollectionCount(((t_getCol)MethodPtr(g_mi_k_get_Pikemen))(kingdom, g_mi_k_get_Pikemen));
            }

            if (s_off_kBerserkers) {
                snap.berserkers = GetCollectionCount(GetField<void*>(kingdom, s_off_kBerserkers));
            } else if (g_mi_k_get_Berserkers) {
                typedef void* (*t_getCol)(void*, const void*);
                snap.berserkers = GetCollectionCount(((t_getCol)MethodPtr(g_mi_k_get_Berserkers))(kingdom, g_mi_k_get_Berserkers));
            }

            if (s_off_kJavelins) {
                snap.javelinThrowers = GetCollectionCount(GetField<void*>(kingdom, s_off_kJavelins));
            } else if (g_mi_k_get_Javelins) {
                typedef void* (*t_getCol)(void*, const void*);
                snap.javelinThrowers = GetCollectionCount(((t_getCol)MethodPtr(g_mi_k_get_Javelins))(kingdom, g_mi_k_get_Javelins));
            } else if (g_mi_k_get_JavelinCount) {
                typedef int (*t_getCnt)(void*, const void*);
                snap.javelinThrowers = ((t_getCnt)MethodPtr(g_mi_k_get_JavelinCount))(kingdom, g_mi_k_get_JavelinCount);
            }

            // 1. Vagrants / Beggars via direct Kingdom._beggars list (O(1) - Zero Scene Traversal)
            int vCount = 0;
            if (s_off_kBeggars) {
                vCount = GetCollectionCount(GetField<void*>(kingdom, s_off_kBeggars));
            } else if (g_mi_k_get_Beggars) {
                typedef void* (*t_getCol)(void*, const void*);
                vCount = GetCollectionCount(((t_getCol)MethodPtr(g_mi_k_get_Beggars))(kingdom, g_mi_k_get_Beggars));
            }
            snap.vagrants = vCount;

            // 2. Ninjas & Peasants: Event-driven UnitCacheManager (O(1) - Zero Scene Traversal)
            SeedUnitCacheIfNeeded(snap.island);
            s_lastSpecialUnitIsland = snap.island;
            s_lastSpecialUnitCheck = now;

            int pCount = 0;
            int nCount = 0;
            int curBiome = GetActiveBiomeIndex();

            AcquireSRWLockExclusive(&s_unitCacheLock);
            for (auto it = s_livePeasants.begin(); it != s_livePeasants.end(); ) {
                void* p = *it;
                if (!p || !IsUnityObjectAlive(p)) {
                    it = s_livePeasants.erase(it);
                    continue;
                }
                void* pGO = fn_get_gameObject ? fn_get_gameObject(p, mi_get_gameObject) : nullptr;
                if (!pGO || !IsUnityObjectAlive(pGO) || (fn_ActiveInHier && !fn_ActiveInHier(pGO, mi_ActiveInHier))) {
                    it = s_livePeasants.erase(it);
                    continue;
                }
                pCount++;
                ++it;
            }

            if (curBiome == 1) {
                for (auto it = s_liveNinjas.begin(); it != s_liveNinjas.end(); ) {
                    void* n = *it;
                    if (!n || !IsUnityObjectAlive(n)) {
                        it = s_liveNinjas.erase(it);
                        continue;
                    }
                    void* nGO = fn_get_gameObject ? fn_get_gameObject(n, mi_get_gameObject) : nullptr;
                    if (!nGO || !IsUnityObjectAlive(nGO) || (fn_ActiveInHier && !fn_ActiveInHier(nGO, mi_ActiveInHier))) {
                        it = s_liveNinjas.erase(it);
                        continue;
                    }
                    nCount++;
                    ++it;
                }
            }
            ReleaseSRWLockExclusive(&s_unitCacheLock);

            s_cachedPeasantCount = pCount;
            s_cachedNinjaCount   = (curBiome == 1) ? nCount : 0;
            snap.ninjas = s_cachedNinjaCount;
            snap.peasants = s_cachedPeasantCount;

            snap.totalCitizens = snap.archers + snap.builders + snap.farmers + snap.knights +
                                 snap.pikemen + snap.ninjas + snap.berserkers + snap.javelinThrowers + snap.peasants;

            // Construction tech: detect stone and iron tech from Kingdom instance (O(1) field access)
            static size_t s_off_stoneTech = 0;
            static size_t s_off_ironTech = 0;
            static bool s_techOffsetsInited = false;
            if (!s_techOffsetsInited) {
                void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
                if (cKingdom) {
                    s_off_stoneTech = FieldOffset(cKingdom, "clientsideStoneTechCapture");
                    s_off_ironTech  = FieldOffset(cKingdom, "clientsideIronTechCapture");
                }
                s_techOffsetsInited = true;
            }
            if (s_off_ironTech) {
                snap.ironUnlocked = *(bool*)((char*)kingdom + s_off_ironTech);
            }
            if (s_off_stoneTech) {
                snap.stoneUnlocked = *(bool*)((char*)kingdom + s_off_stoneTech);
            }

            // Labor alerts
            snap.laborAlert.idleVagrants = snap.vagrants;
            if (snap.builders == 0 && snap.totalCitizens > 0) {
                snap.laborAlert.shortageActive = true;
                snap.laborAlert.message = "No builders available! Kingdom repairs halted.";
            } else {
                snap.laborAlert.shortageActive = false;
            }
        }
    }

    // ── 4. Static Points of Interest (POIs) - Only scan on island change, empty, or every 30s ─
    bool pointsEmpty = false;
    int cachedIsland = -1;
    {
        AcquireSRWLockShared(&s_snapshotLock);
        pointsEmpty = s_cachedSnapshot.points.empty();
        cachedIsland = s_cachedSnapshot.island;
        ReleaseSRWLockShared(&s_snapshotLock);
    }

    // Only scan POIs if the user actually wants the Map or Radar view (and g_config.enableMinimap is on when map is visible)
    static void* s_lastPoiSteed = nullptr;
    static DWORD s_lastForcedPoiTick = 0;
    bool wantsMinimapPois = (g_mapVisible && g_config.enableMinimap) || (g_menuVisible && GetActiveTab() == TAB_IDX_MONITOR);
    bool shouldScanPois = false;
    static std::unordered_set<void*> s_seededPoiTypes;
    static DWORD s_islandLoadGraceUntil = 0;
    bool forceDynamicRescan = false;
    if (wantsMinimapPois) {
        if (s_lastPoiTick == 0 || snap.island != cachedIsland) {
            if (s_islandLoadGraceUntil == 0 || snap.island != cachedIsland) {
                s_islandLoadGraceUntil = now + 500; // Let Unity finish its own world-load fade-in smoothly first
                s_staticPoisCachedForIsland = false;
                s_cachedDynamicEntities.clear();
                s_seededPoiTypes.clear();
                cachedIsland = snap.island;
            }
            if (now >= s_islandLoadGraceUntil) {
                shouldScanPois = true;
                forceDynamicRescan = true;
            }
        } else if (InterlockedCompareExchange(&s_forcePoiRescan, 0, 1) == 1) {
            if (now - s_lastForcedPoiTick >= 350) {
                s_lastForcedPoiTick = now;
                shouldScanPois = true;
                forceDynamicRescan = true;
                s_seededPoiTypes.clear();
            } else {
                // Keep dirty flag armed until cooldown expires
                InterlockedExchange(&s_forcePoiRescan, 1);
            }
        } else if (InterlockedCompareExchange(&s_softPoiRefresh, 0, 1) == 1) {
            if (now - s_lastForcedPoiTick >= 200) {
                s_lastForcedPoiTick = now;
                shouldScanPois = true;
                // O(1) refresh + budgeted 2-per-tick incremental seeding (zero burst freeze!)
            } else {
                InterlockedExchange(&s_softPoiRefresh, 1);
            }
        } else if (pointsEmpty && (now - s_lastPoiTick >= 8000)) {
            shouldScanPois = true;
            forceDynamicRescan = true;
            s_staticPoisCachedForIsland = false;
            s_cachedDynamicEntities.clear();
            s_seededPoiTypes.clear();
        } else if (steed != s_lastPoiSteed || (now - s_lastPoiTick >= 30000)) {
            shouldScanPois = true;
        }
    }

    if (shouldScanPois) {
        s_lastPoiTick = now;
        s_lastPoiSteed = steed;
        snap.points = PointList();
        int findAllBudget = 1; // Cap full-heap FindObjectsOfType calls to at most 1 per 250ms tick!
        bool morePoiTypesPending = false;
        float minX = playerPos.x - 150.0f;
        float maxX = playerPos.x + 150.0f;

        std::vector<float> castleXList;
        std::vector<float> campAndMerchantXList;
        std::unordered_set<std::string> activeSteedKeys;
        if (steed) {
            activeSteedKeys.insert(ResolveSteedLocale(steed).key);
        }

        void* kingdom = mgr ? GetKingdom(mgr) : nullptr;
        float kingdomCampfireX = (kingdom && s_off_kCampfirePos) ? GetField<float>(kingdom, s_off_kCampfirePos) : NAN;
        auto AppendManagedListToVec = [](void* listObj, std::vector<void*>& vec) {
            if (!listObj) return;
            void* lArr = *(void**)((char*)listObj + 0x10);
            int lSize = *(int*)((char*)listObj + 0x18);
            if (!lArr || lSize <= 0 || lSize > 4096) return;
            void** lItems = (void**)((char*)lArr + 0x20);
            for (int k = 0; k < lSize; k++) {
                void* obj = lItems[k];
                if (obj && IsUnityObjectAlive(obj)) {
                    if (std::find(vec.begin(), vec.end(), obj) == vec.end()) {
                        vec.push_back(obj);
                    }
                }
            }
        };

        auto AppendManagedHashSetToVec = [](void* hsObj, std::vector<void*>& vec) {
            if (!hsObj) return;
            void* hsKlass = *(void**)hsObj;
            if (!hsKlass) return;
            static std::unordered_map<void*, std::pair<size_t, size_t>> s_hsOffCache;
            auto it = s_hsOffCache.find(hsKlass);
            size_t off_slots = 0, off_lastIndex = 0;
            if (it != s_hsOffCache.end()) {
                off_slots = it->second.first;
                off_lastIndex = it->second.second;
            } else {
                off_slots = FieldOffset(hsKlass, "_slots");
                if (!off_slots) off_slots = FieldOffset(hsKlass, "m_slots");
                off_lastIndex = FieldOffset(hsKlass, "_lastIndex");
                if (!off_lastIndex) off_lastIndex = FieldOffset(hsKlass, "m_lastIndex");
                s_hsOffCache[hsKlass] = { off_slots, off_lastIndex };
            }
            if (!off_slots || !off_lastIndex) return;
            void* slotsArr = *(void**)((char*)hsObj + off_slots);
            int lastIndex = *(int*)((char*)hsObj + off_lastIndex);
            if (!slotsArr || lastIndex <= 0) return;
            size_t maxLen = *(size_t*)((char*)slotsArr + 0x18);
            if (lastIndex > (int)maxLen) lastIndex = (int)maxLen;
            if (lastIndex > 4096) lastIndex = 4096;
            char* slotBase = (char*)slotsArr + 0x20;
            for (int k = 0; k < lastIndex; k++) {
                char* slot = slotBase + (k * 16);
                int hashCode = *(int*)(slot + 0);
                if (hashCode < 0) continue;
                void* obj = *(void**)(slot + 8);
                if (obj && IsUnityObjectAlive(obj)) {
                    if (std::find(vec.begin(), vec.end(), obj) == vec.end()) {
                        vec.push_back(obj);
                    }
                }
            }
        };

        auto ScanEntityList = [&](void* typeObj, MonitorPointCategory cat, const char* defaultKey, const char* defName, const char* defNameZh, const char* defNameKo, PointList& outList, bool isDynamicType = false) {
            if (!typeObj) return;

            std::vector<void*>& cachedVec = s_cachedDynamicEntities[typeObj];
            if (!cachedVec.empty()) {
                cachedVec.erase(std::remove_if(cachedVec.begin(), cachedVec.end(), [](void* o) {
                    return !o || !IsUnityObjectAlive(o);
                }), cachedVec.end());
            }
            bool hasKingdomFastPath = (kingdom != nullptr) &&
                ((typeObj == g_typeCastle && s_off_kCastle) ||
                 (typeObj == g_typeFarmhouse && s_off_kFarmHouses) ||
                 (typeObj == g_typeSteed && s_off_kSpawnedSteeds));
            bool alreadySeeded = (s_seededPoiTypes.find(typeObj) != s_seededPoiTypes.end());
            bool needFindAll = !hasKingdomFastPath && (!alreadySeeded || (forceDynamicRescan && isDynamicType));
            if (needFindAll) {
                if (findAllBudget > 0 && fn_FindAll) {
                    findAllBudget--;
                    s_seededPoiTypes.insert(typeObj);
                    void* arr = fn_FindAll(typeObj, mi_FindAll);
                    if (arr) {
                        unsigned n = il2cpp_array_length(arr);
                        void** items = (void**)((char*)arr + 0x20);
                        cachedVec.reserve(n);
                        for (unsigned i = 0; i < n; i++) {
                            if (items[i] && IsUnityObjectAlive(items[i]) &&
                                std::find(cachedVec.begin(), cachedVec.end(), items[i]) == cachedVec.end()) {
                                cachedVec.push_back(items[i]);
                            }
                        }
                    }
                } else if (fn_FindAll) {
                    morePoiTypesPending = true;
                }
            }

            // Merge newly built/spawned entities from Kingdom O(1) collections without scene scanning
            if (kingdom) {
                if (typeObj == g_typeCastle && s_off_kCastle) {
                    void* cObj = GetField<void*>(kingdom, s_off_kCastle);
                    if (cObj && IsUnityObjectAlive(cObj) && std::find(cachedVec.begin(), cachedVec.end(), cObj) == cachedVec.end()) {
                        cachedVec.push_back(cObj);
                    }
                } else if (typeObj == g_typeFarmhouse && s_off_kFarmHouses) {
                    AppendManagedHashSetToVec(GetField<void*>(kingdom, s_off_kFarmHouses), cachedVec);
                } else if (typeObj == g_typeSteed && s_off_kSpawnedSteeds) {
                    AppendManagedListToVec(GetField<void*>(kingdom, s_off_kSpawnedSteeds), cachedVec);
                }
            }
            if (typeObj == g_typeFarmland) {
                AcquireSRWLockExclusive(&s_pendingFarmlandLock);
                for (void* fl : s_pendingFarmlands) {
                    if (fl && IsUnityObjectAlive(fl) && std::find(cachedVec.begin(), cachedVec.end(), fl) == cachedVec.end()) {
                        cachedVec.push_back(fl);
                    }
                }
                s_pendingFarmlands.clear();
                ReleaseSRWLockExclusive(&s_pendingFarmlandLock);
            }
            if (typeObj == g_typeSteed && steed && IsUnityObjectAlive(steed)) {
                if (std::find(cachedVec.begin(), cachedVec.end(), steed) == cachedVec.end()) {
                    cachedVec.push_back(steed);
                }
            }

            unsigned n = (unsigned)cachedVec.size();
            if (n == 0) return;
            void** items = cachedVec.data();

            bool isCastle = (strcmp(defaultKey, "castle") == 0);
            bool isCampfire = (strcmp(defaultKey, "campfire") == 0);
            std::vector<float> addedX;
            addedX.reserve(n);

            for (unsigned i = 0; i < n; i++) {
                if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                void* go = fn_get_gameObject ? fn_get_gameObject(items[i], mi_get_gameObject) : nullptr;
                if (!go || !IsUnityObjectAlive(go)) continue;

                if (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier)) continue;

                Vector3 p = GetObjPos(items[i]);
                minX = std::min(minX, p.x);
                maxX = std::max(maxX, p.x);

                // If Castle, record position
                if (isCastle) {
                    castleXList.push_back(p.x);
                }
                if (typeObj == g_typeCamp || typeObj == g_typeMerchantSpawner) {
                    campAndMerchantXList.push_back(p.x);
                }

                // 1. If Campfire, ignore if near a Castle, BeggarCamp, or MerchantSpawner (which have prop Campfire scripts!)
                if (isCampfire) {
                    bool skipCampfire = false;
                    for (float cx : castleXList) {
                        if (std::abs(cx - p.x) <= 4.0f) {
                            skipCampfire = true;
                            break;
                        }
                    }
                    if (!skipCampfire) {
                        for (float cmx : campAndMerchantXList) {
                            if (std::abs(cmx - p.x) <= 8.0f) {
                                skipCampfire = true;
                                break;
                            }
                        }
                    }
                    if (!skipCampfire && !std::isnan(kingdomCampfireX) && std::abs(p.x - kingdomCampfireX) > 6.0f) {
                        skipCampfire = true;
                    }
                    if (skipCampfire) continue;
                }

                // 2. Spatial deduplication for same entity type
                bool duplicate = false;
                float thresh = (defaultKey && strcmp(defaultKey, "farmhouse") == 0) ? 12.0f : 2.0f;
                for (float prevX : addedX) {
                    if (std::abs(prevX - p.x) <= thresh) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate) continue;

                MonitorPoint pt;
                pt.x = p.x;
                pt.y = p.y;
                pt.category = cat;
                pt.key = defaultKey;
                pt.name = defName;
                pt.nameZh = defNameZh;
                pt.nameKo = defNameKo;

                const CatalogEntry* entry = FindCatalogEntry(defaultKey);
                if (entry) {
                    pt.name = entry->name;
                    pt.nameZh = entry->nameZh;
                    pt.nameKo = entry->nameKo;
                }

                // Enrich POI with exact mount name, hermit type, statue deity, camp vagrant count, chest gems, or portal type!
                static size_t s_off_ss_steeds = 0, s_off_ss_pool = 0, s_off_ss_hasSpawned = 0, s_off_ss_price = 0;
                static void*  s_mi_ss_get_HasSpawned = nullptr;
                static size_t s_off_camp_beggars = 0;
                static size_t s_off_cabin_hermitType = 0, s_off_cabin_price = 0;
                static size_t s_off_statue_deity = 0;
                static size_t s_off_gemChest_gems = 0, s_off_gemChest_open = 0;
                static size_t s_off_portal_type = 0, s_off_portal_state = 0;
                static bool s_poiFieldsInited = false;
                if (!s_poiFieldsInited) {
                    void* cSS = FindClass("Assembly-CSharp", "", "SteedSpawn");
                    if (cSS) {
                        s_off_ss_steeds = FieldOffset(cSS, "steeds");
                        s_off_ss_pool = FieldOffset(cSS, "steedPool");
                        s_off_ss_hasSpawned = FieldOffset(cSS, "_clientsideHasSpawned");
                        s_off_ss_price = FieldOffset(cSS, "price");
                        s_mi_ss_get_HasSpawned = FindMethod(cSS, "get_HasSpawned", 0);
                        if (!s_mi_ss_get_HasSpawned) s_mi_ss_get_HasSpawned = FindMethod(cSS, "get__hasSpawned", 0);
                    }
                    void* cBC = FindClass("Assembly-CSharp", "", "BeggarCamp");
                    if (cBC) s_off_camp_beggars = FieldOffset(cBC, "_beggars");
                    void* cCab = FindClass("Assembly-CSharp", "", "Cabin");
                    if (cCab) {
                        s_off_cabin_hermitType = FieldOffset(cCab, "hermitType");
                        s_off_cabin_price = FieldOffset(cCab, "price");
                    }
                    void* cStat = FindClass("Assembly-CSharp", "", "Statue");
                    if (cStat) {
                        s_off_statue_deity = FieldOffset(cStat, "deity");
                    }
                    void* cGC = FindClass("Assembly-CSharp", "", "PayableGemChest");
                    if (cGC) {
                        s_off_gemChest_gems = FieldOffset(cGC, "_gemsStored");
                        s_off_gemChest_open = FieldOffset(cGC, "isOpen");
                    }
                    void* cPort = FindClass("Assembly-CSharp", "", "Portal");
                    if (cPort) {
                        s_off_portal_type = FieldOffset(cPort, "type");
                        s_off_portal_state = FieldOffset(cPort, "<state>k__BackingField");
                    }
                    s_poiFieldsInited = true;
                }

                // A. SteedSpawn: Resolve exact mount inside SteedSpawn.steedPool[0] or steeds[0]
                if (typeObj == g_typeSteedSpawn) {
                    bool alreadySpawned = false;
                    if (s_mi_ss_get_HasSpawned && MethodPtr(s_mi_ss_get_HasSpawned)) {
                        typedef bool (*t_hasSp)(void*, const void*);
                        alreadySpawned = ((t_hasSp)MethodPtr(s_mi_ss_get_HasSpawned))(items[i], s_mi_ss_get_HasSpawned);
                    }
                    if (!alreadySpawned && s_off_ss_hasSpawned && *(bool*)((char*)items[i] + s_off_ss_hasSpawned)) {
                        alreadySpawned = true;
                    }
                    void* steedPrefab = nullptr;
                    if (s_off_ss_pool) {
                        void* sList = *(void**)((char*)items[i] + s_off_ss_pool);
                        if (sList) {
                            void* lArr = *(void**)((char*)sList + 0x10);
                            int lSize = *(int*)((char*)sList + 0x18);
                            if (lSize <= 0) {
                                // SteedSpawn.Start() / SpawnSteeds() clears steedPool once spawned!
                                alreadySpawned = true;
                            } else if (lArr) {
                                steedPrefab = *(void**)((char*)lArr + 0x20);
                            }
                        }
                    }
                    if (alreadySpawned) continue;

                    if (!steedPrefab && s_off_ss_steeds) {
                        void* sArr = *(void**)((char*)items[i] + s_off_ss_steeds);
                        if (sArr && il2cpp_array_length(sArr) > 0) {
                            steedPrefab = *(void**)((char*)sArr + 0x20);
                        }
                    }
                    if (steedPrefab) {
                        MountLocaleEntry mle = ResolveSteedLocale(steedPrefab);
                        // If this mount is already spawned and alive on the island (or ridden by the player), skip the shrine!
                        if (activeSteedKeys.count(mle.key) > 0) continue;
                        pt.key = mle.key;
                        pt.name = mle.en;
                        pt.nameZh = mle.zh;
                        pt.nameKo = mle.ko;
                    }
                    if (s_off_ss_price) {
                        pt.upgradeCost = *(int*)((char*)items[i] + s_off_ss_price);
                    }
                }
                // B. Active Steed in scene (unridden mounts waiting on the island)
                else if (typeObj == g_typeSteed) {
                    if (items[i] == steed) continue; // Skip the steed currently ridden by the monarch!
                    MountLocaleEntry mle = ResolveSteedLocale(items[i]);
                    if (!activeSteedKeys.insert(mle.key).second) continue; // Never list duplicate mounts of the same type on the map!
                    pt.key = mle.key;
                    pt.name = mle.en;
                    pt.nameZh = mle.zh;
                    pt.nameKo = mle.ko;
                }
                // C. BeggarCamp: Read live vagrant count in this specific camp
                else if (typeObj == g_typeCamp && s_off_camp_beggars) {
                    void* bList = *(void**)((char*)items[i] + s_off_camp_beggars);
                    if (bList) {
                        pt.campPeople = GetCollectionCount(bList);
                    }
                }
                // D. Cabin: Resolve specific Hermit name from Cabin.hermitType
                else if (typeObj == g_typeCabin && s_off_cabin_hermitType) {
                    int hType = *(int*)((char*)items[i] + s_off_cabin_hermitType);
                    const char* hKey = nullptr;
                    switch (hType) {
                        case 0: hKey = "hermitstable"; break;
                        case 1: hKey = "hermithorn"; break;
                        case 2: hKey = "hermitballista"; break;
                        case 3: hKey = "hermitbaker"; break;
                        case 4: hKey = "hermitknight"; break;
                        case 6: hKey = "hermitfire"; break;
                        default: break;
                    }
                    if (hKey) {
                        const CatalogEntry* hEntry = FindCatalogEntry(hKey);
                        if (hEntry) {
                            pt.key = hKey;
                            pt.name = hEntry->name;
                            pt.nameZh = hEntry->nameZh;
                            pt.nameKo = hEntry->nameKo;
                        }
                    } else if (hType == 5) {
                        pt.name = "Persephone Hermit";
                        pt.nameZh = "冥后隐士";
                        pt.nameKo = "페르세포네 은둔자";
                    } else if (hType == 7) {
                        pt.key = "hermitdemolisher";
                        pt.name = "Demolisher Hermit";
                        pt.nameZh = "爆破隐士";
                        pt.nameKo = "파괴자 은둔자";
                    }
                    if (s_off_cabin_price) pt.upgradeCost = *(int*)((char*)items[i] + s_off_cabin_price);
                }
                // E. Statue: Resolve specific Deity (0=Archer, 1=Worker, 2=Knight, 3=Farmer, 4=Time, 5=Pike, 6=Javelin)
                else if (typeObj == g_typeStatue && s_off_statue_deity) {
                    int deity = *(int*)((char*)items[i] + s_off_statue_deity);
                    const char* sKey = nullptr;
                    switch (deity) {
                        case 0: sKey = "statuearcher"; break;
                        case 1: sKey = "statueworker"; break;
                        case 2: sKey = "statueknight"; break;
                        case 3: sKey = "statuefarmer"; break;
                        case 4: sKey = "statuetime";   break;
                        default: break;
                    }
                    if (sKey) {
                        const CatalogEntry* sEntry = FindCatalogEntry(sKey);
                        if (sEntry) {
                            pt.key = sKey;
                            pt.name = sEntry->name;
                            pt.nameZh = sEntry->nameZh;
                            pt.nameKo = sEntry->nameKo;
                        }
                    } else if (deity == 5) {
                        pt.key = "statuepike";
                        pt.name = "Pikeman Statue";
                        pt.nameZh = "长枪兵神像";
                        pt.nameKo = "창병 석상";
                    } else if (deity == 6) {
                        pt.key = "statuejavelin";
                        pt.name = "Javelin Statue";
                        pt.nameZh = "标枪兵神像";
                        pt.nameKo = "투창병 석상";
                    }
                }
                // F. Gem Chest: Skip if already opened and empty, or show gem count
                else if (typeObj == g_typeGemChest) {
                    if (s_off_gemChest_open && *(bool*)((char*)items[i] + s_off_gemChest_open)) {
                        int gemsLeft = s_off_gemChest_gems ? *(int*)((char*)items[i] + s_off_gemChest_gems) : 0;
                        if (gemsLeft <= 0) continue;
                    }
                    pt.name = "Gem Chest";
                    pt.nameZh = "宝石箱";
                    pt.nameKo = "보석 상자";
                    if (s_off_gemChest_gems) pt.campPeople = *(int*)((char*)items[i] + s_off_gemChest_gems);
                }
                // G. Portal: Distinguish Cliff Portal (1) vs Dock Portal (2) vs Regular Greed Portal (0), skip destroyed
                else if (typeObj == g_typePortal) {
                    if (s_off_portal_state) {
                        int pState = *(int*)((char*)items[i] + s_off_portal_state);
                        // Portal.State: 0=Open, 1=Closed, 2=Crumbled, 3=Rebuilding, 4=Passable, 5=Destroyed
                        if (pState == 2 || pState == 4 || pState == 5) continue;
                    }
                    if (s_off_portal_type) {
                        int pType = *(int*)((char*)items[i] + s_off_portal_type);
                        // Portal.Type: 0=Regular, 1=Cliff, 2=Dock
                        if (pType == 1 /*Cliff*/) {
                            const CatalogEntry* cEntry = FindCatalogEntry("cave");
                            if (cEntry) {
                                pt.key = "cave";
                                pt.name = cEntry->name;
                                pt.nameZh = cEntry->nameZh;
                                pt.nameKo = cEntry->nameKo;
                            }
                        } else if (pType == 2 /*Dock*/) {
                            pt.key = "portal";
                            pt.name = "Dock Portal";
                            pt.nameZh = "码头传送门";
                            pt.nameKo = "항구 포털";
                        }
                    }
                }

                addedX.push_back(p.x);
                outList.push_back(pt);
            }
        };

        // 2. Dynamic POIs that can be built, spawned, opened, or destroyed during gameplay
        ScanEntityList(g_typeCastle,          MonitorPointCategory::Building, "castle",       "Castle", "城堡", "성/본부", snap.points, true);
        ScanEntityList(g_typeCamp,            MonitorPointCategory::Camp,     "beggarcamp",   "Vagrant Camp", "游民营地", "난민 캠프", snap.points, true);
        ScanEntityList(g_typeMerchantSpawner, MonitorPointCategory::Special,  "merchant",     "Merchant House", "商人营地", "상인 캠프", snap.points, true);
        ScanEntityList(g_typeCampfire,        MonitorPointCategory::Building, "campfire",     "Campfire", "营火/营地中心", "모닥불/본부", snap.points, true);
        ScanEntityList(g_typeCitizenHouse, MonitorPointCategory::Building, "citizenhouse", "Citizen House", "市民之家", "시민의 집", snap.points, true);
        ScanEntityList(g_typePortal,       MonitorPointCategory::Enemy,    "portal",       "Greed Portal", "敌方传送门", "그리드 포털", snap.points, true);
        ScanEntityList(g_typeChest,        MonitorPointCategory::Special,  "chest",        "Treasure Chest", "宝箱", "보물 상자", snap.points, true);
        ScanEntityList(g_typeGemChest,     MonitorPointCategory::Special,  "chest",        "Gem Chest", "宝石箱", "보석 상자", snap.points, true);
        ScanEntityList(g_typeForge,        MonitorPointCategory::Special,  "sword",        "Payable Forge", "锻造铁匠铺", "대장간", snap.points, true);
        ScanEntityList(g_typeFarmhouse,    MonitorPointCategory::Building, "farmhouse",    "Farmhouse", "农舍", "농가", snap.points, true);
        ScanEntityList(g_typeFarmland,     MonitorPointCategory::Building, "farmland",     "Farmland", "农田", "농경지", snap.points, true);
        ScanEntityList(g_typeBoat,         MonitorPointCategory::Special,  "boat",         "Boat", "船只", "배", snap.points, true);
        ScanEntityList(g_typeWharf,        MonitorPointCategory::Special,  "wharf",        "Wharf", "码头", "선착장", snap.points, true);
        ScanEntityList(g_typeSteed,        MonitorPointCategory::Mount,    "horse",        "Mount", "坐骑", "탈것", snap.points, true);
        ScanEntityList(g_typeSteedSpawn,   MonitorPointCategory::Mount,    "horse",        "Steed Spawn", "坐骑刷新点", "탈것 생성점", snap.points, true);

        // Scan Walls for bounds & frontier outer wall (using cached entity pointers + Kingdom._walls HashSet)
        float leftmostWallX = 1e9f, rightmostWallX = -1e9f;
        if (g_typeWall) {
            std::vector<void*>& cachedWalls = s_cachedDynamicEntities[g_typeWall];
            if (!cachedWalls.empty()) {
                cachedWalls.erase(std::remove_if(cachedWalls.begin(), cachedWalls.end(), [](void* o) {
                    return !o || !IsUnityObjectAlive(o);
                }), cachedWalls.end());
            }
            bool hasWallFastPath = (kingdom != nullptr && s_off_kWalls != 0);
            if (!hasWallFastPath && ((cachedWalls.empty() && !s_staticPoisCachedForIsland) || forceDynamicRescan) && fn_FindAll) {
                if (findAllBudget > 0) {
                    findAllBudget--;
                    void* arr = fn_FindAll(g_typeWall, mi_FindAll);
                    if (arr) {
                        unsigned n = il2cpp_array_length(arr);
                        void** items = (void**)((char*)arr + 0x20);
                        cachedWalls.reserve(n);
                        for (unsigned i = 0; i < n; i++) {
                            if (items[i] && IsUnityObjectAlive(items[i]) &&
                                std::find(cachedWalls.begin(), cachedWalls.end(), items[i]) == cachedWalls.end()) {
                                cachedWalls.push_back(items[i]);
                            }
                        }
                    }
                } else {
                    morePoiTypesPending = true;
                }
            }
            if (kingdom && s_off_kWalls) {
                AppendManagedHashSetToVec(GetField<void*>(kingdom, s_off_kWalls), cachedWalls);
            }
            unsigned n = (unsigned)cachedWalls.size();
            if (n > 0) {
                void** items = cachedWalls.data();
                std::vector<float> wallXList;
                wallXList.reserve(32);
                for (unsigned i = 0; i < n; i++) {
                    if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                    void* go = fn_get_gameObject ? fn_get_gameObject(items[i], mi_get_gameObject) : nullptr;
                    if (!go || !IsUnityObjectAlive(go)) continue;
                    if (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier)) continue;

                    Vector3 p = GetObjPos(items[i]);
                    minX = std::min(minX, p.x);
                    maxX = std::max(maxX, p.x);

                    if (p.x < leftmostWallX) {
                        leftmostWallX = p.x;
                        snap.wallAlert.leftX = p.x;
                        snap.wallAlert.leftHpPct = 1.0f;
                    }
                    if (p.x > rightmostWallX) {
                        rightmostWallX = p.x;
                        snap.wallAlert.rightX = p.x;
                        snap.wallAlert.rightHpPct = 1.0f;
                    }

                    // Spatial deduplication: do not add duplicate wall segment within 3.0f
                    bool duplicate = false;
                    for (float wx : wallXList) {
                        if (std::abs(wx - p.x) <= 3.0f) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (duplicate) continue;
                    wallXList.push_back(p.x);

                    MonitorPoint pt;
                    pt.x = p.x;
                    pt.y = p.y;
                    pt.category = MonitorPointCategory::Building;
                    pt.key = "wall";
                    pt.name = "Wall";
                    pt.nameZh = "城墙";
                    pt.nameKo = "성벽";
                    snap.points.push_back(pt);
                }
            }
        }

        // 1. Static Island Landmarks: Budgeted (uses same 2-FindAll-per-tick cap, zero load stutter!)
        if (!s_staticPoisCachedForIsland) {
            if (findAllBudget > 0) {
                s_staticIslandPois.clear();
                ScanEntityList(g_typeStatue,          MonitorPointCategory::Special,  "statuearcher", "Shrine Statue", "神像", "석상 신단", s_staticIslandPois);
                ScanEntityList(g_typeMtOlympusStatue, MonitorPointCategory::Special,  "statuearcher", "Olympus Shrine", "奥林匹斯神像", "올림푸스 신단", s_staticIslandPois);
                ScanEntityList(g_typeTimedStatue,     MonitorPointCategory::Special,  "statuearcher", "Timed Shrine", "限时神像", "시간 한정 신단", s_staticIslandPois);
                ScanEntityList(g_typeTimeStatue,      MonitorPointCategory::Special,  "statuearcher", "Time Shrine", "时间神像", "시간의 신단", s_staticIslandPois);
                ScanEntityList(g_typeCrownStatue,     MonitorPointCategory::Special,  "statuearcher", "Crown Shrine", "王冠神像", "왕관 신단", s_staticIslandPois);
                ScanEntityList(g_typeRulerStatue,     MonitorPointCategory::Special,  "statuearcher", "Ruler Shrine", "君主神像", "군주 신단", s_staticIslandPois);
                ScanEntityList(g_typeThorStatue,      MonitorPointCategory::Special,  "statuearcher", "Thor Puzzle Shrine", "索尔谜题神像", "토르 수수께끼 신단", s_staticIslandPois);
                ScanEntityList(g_typeMasonShrine,     MonitorPointCategory::Special,  "quarry",       "Mason Shrine", "石匠神像", "석공 신단", s_staticIslandPois);
                ScanEntityList(g_typeEraUpgrade,      MonitorPointCategory::Special,  "quarry",       "Tech Shrine", "科技设施/石矿/铁矿", "기술 업그레이드 신단", s_staticIslandPois);
                ScanEntityList(g_typeMine,            MonitorPointCategory::Special,  "mine",         "Iron Shrine", "铁矿设施", "철기 신단", s_staticIslandPois);
                ScanEntityList(g_typeQuarry,          MonitorPointCategory::Special,  "quarry",       "Stone Shrine", "石矿设施", "석재 신단", s_staticIslandPois);
                ScanEntityList(g_typeCabin,           MonitorPointCategory::Special,  "cabin",        "Hermit Cabin", "隐士小屋", "은둔자의 오두막", s_staticIslandPois);
                if (!morePoiTypesPending) {
                    s_staticMinX = minX;
                    s_staticMaxX = maxX;
                    s_staticPoisCachedForIsland = true;
                }
            } else {
                morePoiTypesPending = true;
            }
        } else {
            minX = std::min(minX, s_staticMinX);
            maxX = std::max(maxX, s_staticMaxX);
        }

        if (morePoiTypesPending) {
            InterlockedExchange(&s_softPoiRefresh, 1);
        }

        // Append cached static island POIs
        for (const auto& sp : s_staticIslandPois.vec()) {
            snap.points.push_back(sp);
        }

        float wbLeft = -300.0f, wbRight = 300.0f;
        bool hasWb = false;
        static void* cWorld = nullptr;
        if (!cWorld) cWorld = FindClass("Assembly-CSharp", "", "World");
        if (cWorld && mgr) {
            void* world = s_off_mgrWorld ? *(void**)((char*)mgr + s_off_mgrWorld) : nullptr;
            if (world) {
                static size_t s_off_wb = 0;
                if (!s_off_wb) s_off_wb = FieldOffset(cWorld, "worldBounds");
                if (!s_off_wb) s_off_wb = FieldOffset(cWorld, "worldBoundsStrict");
                if (s_off_wb) {
                    void* sided = *(void**)((char*)world + s_off_wb);
                    if (sided) {
                        float l = *(float*)((char*)sided + 0x10);
                        float r = *(float*)((char*)sided + 0x14);
                        if (r > l + 50.0f) {
                            wbLeft = l;
                            wbRight = r;
                            hasWb = true;
                        }
                    }
                }
            }
        }

        if (hasWb) {
            snap.leftBound = std::min(wbLeft, minX - 25.0f);
            snap.rightBound = std::max(wbRight, maxX + 25.0f);
        } else {
            snap.leftBound = minX - 40.0f;
            snap.rightBound = maxX + 40.0f;
        }

        int wallCnt = 0;
        int portalCnt = 0;
        for (const auto& pt : snap.points.vec()) {
            if (pt.key == "wall") wallCnt++;
            else if (pt.key == "portal" || pt.key == "cave") portalCnt++;
        }
        snap.standingWalls = wallCnt;
        snap.intactPortals = portalCnt;
        if (forceDynamicRescan) {
            LogVerbose("MAP", "POI refresh: %zu points (%d walls, %d portals)",
                       snap.points.size(), wallCnt, portalCnt);
        }

        snap.hasCastleX = false;
        if (kingdom && s_off_kCastle) {
            void* cObj = *(void**)((char*)kingdom + s_off_kCastle);
            if (cObj && IsUnityObjectAlive(cObj)) {
                Vector3 cp = GetObjPos(cObj);
                if (cp.x > -2500.0f && cp.x < 2500.0f && !std::isnan(cp.x) && !std::isinf(cp.x)) {
                    snap.castleX = cp.x;
                    snap.hasCastleX = true;
                }
            }
        }
    }
    // Note: When shouldScanPois is false, points/bounds are preserved in s_cachedSnapshot (Zero vector heap copy!)

    // ── 5. Scan Enemies & Form Clusters via Direct EnemyManager (Zero Scene Traversal) ─
    if (uiWantsMapOrRadar) {
        static DWORD s_lastEnemyScan = 0;
        static std::vector<EnemyCluster> s_cachedEnemyClusters;
        if (now - s_lastEnemyScan >= 500) {
            s_lastEnemyScan = now;
            std::vector<float> enemyPositions;
            std::unordered_set<void*> seenEnemies;

            static void* cEM = nullptr;
            if (!cEM) cEM = FindClass("Assembly-CSharp", "", "EnemyManager");
            static size_t s_off_emEnemies = 0;
            static size_t s_off_emIndepEnemies = 0;
            static size_t s_off_mgrEnemies = 0;
            static bool s_emOffsetsInited = false;
            if (!s_emOffsetsInited) {
                if (g_cManagers) {
                    s_off_mgrEnemies = FieldOffset(g_cManagers, "_enemyManager");
                    if (!s_off_mgrEnemies) s_off_mgrEnemies = FieldOffset(g_cManagers, "enemyManager");
                    if (!s_off_mgrEnemies) s_off_mgrEnemies = FieldOffset(g_cManagers, "<enemyManager>k__BackingField");
                    if (!s_off_mgrEnemies) s_off_mgrEnemies = FieldOffset(g_cManagers, "_enemies");
                    if (!s_off_mgrEnemies) s_off_mgrEnemies = FieldOffset(g_cManagers, "enemies");
                }
                if (cEM) {
                    s_off_emEnemies = FieldOffset(cEM, "_enemies");
                    s_off_emIndepEnemies = FieldOffset(cEM, "_independentEnemies");
                }
                s_emOffsetsInited = true;
            }

            void* em = (mgr && s_off_mgrEnemies) ? *(void**)((char*)mgr + s_off_mgrEnemies) : nullptr;
            auto CollectFromHashSet = [&](size_t offset) {
                if (!em || !offset) return;
                void* hs = *(void**)((char*)em + offset);
                if (!hs) return;
                void* hsKlass = *(void**)hs;
                if (!hsKlass) return;

                static size_t s_off_hsSlots = 0;
                static size_t s_off_hsLastIndex = 0;
                static size_t s_off_hsCount = 0;
                static bool s_hsOffsetsInited = false;
                if (!s_hsOffsetsInited) {
                    s_off_hsSlots = FieldOffset(hsKlass, "_slots");
                    s_off_hsLastIndex = FieldOffset(hsKlass, "_lastIndex");
                    s_off_hsCount = FieldOffset(hsKlass, "_count");
                    s_hsOffsetsInited = true;
                }

                if (!s_off_hsSlots) return;

                void* slotsArr = *(void**)((char*)hs + s_off_hsSlots);
                int count = s_off_hsCount ? *(int*)((char*)hs + s_off_hsCount) : 0;
                int lastIndex = s_off_hsLastIndex ? *(int*)((char*)hs + s_off_hsLastIndex) : 0;
                if (!slotsArr || count <= 0 || lastIndex <= 0) return;

                size_t maxLen = *(size_t*)((char*)slotsArr + 0x18);
                if (lastIndex > (int)maxLen) lastIndex = (int)maxLen;
                char* slotBase = (char*)slotsArr + 0x20;
                for (int i = 0; i < lastIndex; i++) {
                    char* slot = slotBase + (i * 16);
                    int hashCode = *(int*)(slot + 0);
                    if (hashCode < 0) continue; // Unoccupied or deleted slot
                    void* enemy = *(void**)(slot + 8);
                    if (!IsUnityObjectAlive(enemy)) continue;
                    if (!seenEnemies.insert(enemy).second) continue; // Prevent double counting across _enemies and _independentEnemies!
                    void* go = fn_get_gameObject ? fn_get_gameObject(enemy, mi_get_gameObject) : nullptr;
                    if (!IsUnityObjectAlive(go)) continue;
                    if (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier)) continue;
                    Vector3 p = GetObjPos(enemy);
                    enemyPositions.push_back(p.x);
                }
            };

            bool didEnemyScan = false;
            if (em) {
                CollectFromHashSet(s_off_emEnemies);
                CollectFromHashSet(s_off_emIndepEnemies);
                didEnemyScan = true;
            } else if (g_typeEnemy && fn_FindAll) {
                static DWORD s_lastFallbackEnemyScan = 0;
                if (now - s_lastFallbackEnemyScan >= 5000) {
                    s_lastFallbackEnemyScan = now;
                    didEnemyScan = true;
                    void* arr = fn_FindAll(g_typeEnemy, mi_FindAll);
                    if (arr) {
                        unsigned n = il2cpp_array_length(arr);
                        void** items = (void**)((char*)arr + 0x20);
                        for (unsigned i = 0; i < n; i++) {
                            if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                            void* go = fn_get_gameObject ? fn_get_gameObject(items[i], mi_get_gameObject) : nullptr;
                            if (!go || !IsUnityObjectAlive(go) || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) continue;
                            Vector3 p = GetObjPos(items[i]);
                            enemyPositions.push_back(p.x);
                        }
                    }
                }
            }

            if (didEnemyScan) {
                std::sort(enemyPositions.begin(), enemyPositions.end());
                std::vector<EnemyCluster> clusters;
                for (float ex : enemyPositions) {
                    if (clusters.empty() || std::abs(ex - clusters.back().x) > 12.0f) {
                        EnemyCluster c;
                        c.x = ex;
                        c.distance = std::abs(ex - playerPos.x);
                        c.direction = (ex > playerPos.x) ? -1 : 1;
                        c.totalCount = 1;
                        c.greedlings = 1;
                        clusters.push_back(c);
                    } else {
                        clusters.back().totalCount++;
                        clusters.back().greedlings++;
                        clusters.back().x = (clusters.back().x + ex) * 0.5f;
                        clusters.back().distance = std::abs(clusters.back().x - playerPos.x);
                    }
                }
                s_cachedEnemyClusters = std::move(clusters);
            }
        }
        snap.enemyClusters = s_cachedEnemyClusters;
    }

    // ── 6. Save atomic snapshot with zero-allocation double-buffering ─────────
    float closestDist = 4.0f;
    snap.hasProximity = false;

    AcquireSRWLockExclusive(&s_snapshotLock);

    // If POIs were rescanned, move points and bounds atomically (no heap copying!)
    if (shouldScanPois) {
        s_cachedSnapshot.points = std::move(snap.points);
        s_cachedSnapshot.leftBound = snap.leftBound;
        s_cachedSnapshot.rightBound = snap.rightBound;
        s_cachedSnapshot.castleX = snap.castleX;
        s_cachedSnapshot.hasCastleX = snap.hasCastleX;
        s_cachedSnapshot.wallAlert = snap.wallAlert;
        s_cachedSnapshot.standingWalls = snap.standingWalls;
        s_cachedSnapshot.intactPortals = snap.intactPortals;
    }

    // If enemy clusters were updated, move them atomically
    if (uiWantsMapOrRadar) {
        s_cachedSnapshot.enemyClusters = snap.enemyClusters;
    }

    // Update all dynamic fields in-place on s_cachedSnapshot (0 allocations!)
    s_cachedSnapshot.playing = snap.playing;
    s_cachedSnapshot.player = snap.player;
    s_cachedSnapshot.day = snap.day;
    s_cachedSnapshot.islandDays = snap.islandDays;
    s_cachedSnapshot.currentTime = snap.currentTime;
    s_cachedSnapshot.bankCoins = snap.bankCoins;
    s_cachedSnapshot.bankUnlocked = snap.bankUnlocked;
    s_cachedSnapshot.phase = snap.phase;
    s_cachedSnapshot.daysUntilBloodMoon = snap.daysUntilBloodMoon;
    s_cachedSnapshot.season = snap.season;
    s_cachedSnapshot.island = snap.island;
    s_cachedSnapshot.archers = snap.archers;
    s_cachedSnapshot.knights = snap.knights;
    s_cachedSnapshot.squires = snap.squires;
    s_cachedSnapshot.promotedKnights = snap.promotedKnights;
    s_cachedSnapshot.builders = snap.builders;
    s_cachedSnapshot.farmers = snap.farmers;
    s_cachedSnapshot.pikemen = snap.pikemen;
    s_cachedSnapshot.ninjas = snap.ninjas;
    s_cachedSnapshot.berserkers = snap.berserkers;
    s_cachedSnapshot.javelinThrowers = snap.javelinThrowers;
    s_cachedSnapshot.peasants = snap.peasants;
    s_cachedSnapshot.vagrants = snap.vagrants;
    s_cachedSnapshot.totalCitizens = snap.totalCitizens;
    s_cachedSnapshot.stoneUnlocked = snap.stoneUnlocked;
    s_cachedSnapshot.ironUnlocked = snap.ironUnlocked;
    s_cachedSnapshot.laborAlert = snap.laborAlert;

    // Proximity check on persistent cached points array (zero copies)
    for (const auto& pt : s_cachedSnapshot.points) {
        float d = std::abs(pt.x - playerPos.x);
        if (d < closestDist) {
            closestDist = d;
            s_cachedSnapshot.proximityPoint = pt;
            s_cachedSnapshot.hasProximity = true;
        }
    }
    if (!s_cachedSnapshot.hasProximity) {
        s_cachedSnapshot.proximityPoint = MonitorPoint{};
    }

    ReleaseSRWLockExclusive(&s_snapshotLock);
}

MonitorSnapshot GetMonitorSnapshotCopy() {
    AcquireSRWLockShared(&s_snapshotLock);
    MonitorSnapshot copy = s_cachedSnapshot;
    ReleaseSRWLockShared(&s_snapshotLock);
    return copy;
}

void TeleportMonarchTo(float targetX, const char* label) {
    std::string lbl = label ? label : "";
    QueueAction([targetX, lbl]() {
        void* player = GetCurrentPlayer();
        if (!player || !fn_get_transform || !fn_get_position || !fn_set_position) return;
        void* tr = fn_get_transform(player, mi_get_transform);
        if (!tr) return;
        Vector3 curPos = fn_get_position(tr, mi_get_position);
        Vector3 newPos = { targetX, curPos.y, curPos.z };
        fn_set_position(tr, newPos, mi_set_position);
        if (!lbl.empty()) {
            LogAction("Teleport", LogType::Success, "Teleported to %s (X=%.1f)", lbl.c_str(), targetX);
        } else {
            LogAction("Teleport", LogType::Action, "Teleported Monarch to X=%.1f", targetX);
        }
    });
}

void TeleportToCampfire() {
    MonitorSnapshot snap = GetMonitorSnapshotCopy();
    if (snap.hasCastleX) {
        TeleportMonarchTo(snap.castleX, "Town Center");
        return;
    }
    for (const auto& pt : snap.points) {
        if (pt.key == "campfire" || pt.key == "castle") {
            TeleportMonarchTo(pt.x, "Town Center");
            return;
        }
    }
    LogAction("Teleport", LogType::Error, "Town Center / Campfire not found");
}

void TeleportToLeftWall() {
    MonitorSnapshot snap = GetMonitorSnapshotCopy();
    bool found = false;
    float minX = 1e9f;
    for (const auto& pt : snap.points) {
        if (pt.key == "wall") {
            if (!found || pt.x < minX) { minX = pt.x; found = true; }
        }
    }
    if (found) {
        TeleportMonarchTo(minX, "Leftmost Wall");
    } else {
        LogAction("Teleport", LogType::Info, "No standing walls found");
    }
}

void TeleportToRightWall() {
    MonitorSnapshot snap = GetMonitorSnapshotCopy();
    bool found = false;
    float maxX = -1e9f;
    for (const auto& pt : snap.points) {
        if (pt.key == "wall") {
            if (!found || pt.x > maxX) { maxX = pt.x; found = true; }
        }
    }
    if (found) {
        TeleportMonarchTo(maxX, "Rightmost Wall");
    } else {
        LogAction("Teleport", LogType::Info, "No standing walls found");
    }
}

void TeleportToNextFarmland() {
    static int s_farmCycleIdx = 0;
    static int s_lastFarmIsland = -1;
    MonitorSnapshot snap = GetMonitorSnapshotCopy();
    if (snap.island != s_lastFarmIsland) {
        s_farmCycleIdx = 0;
        s_lastFarmIsland = snap.island;
    }
    std::vector<float> farms;
    for (const auto& pt : snap.points) {
        if (pt.key == "farmhouse" || pt.key == "farmland") {
            farms.push_back(pt.x);
        }
    }
    if (farms.empty()) {
        LogAction("Teleport", LogType::Info, "No farmlands found on this island");
        return;
    }
    std::sort(farms.begin(), farms.end());
    // Deduplicate overlapping farmhouse/farmland points within 6m
    std::vector<float> uniqueFarms;
    for (float x : farms) {
        if (uniqueFarms.empty() || std::abs(x - uniqueFarms.back()) > 6.0f) {
            uniqueFarms.push_back(x);
        }
    }
    int count = (int)uniqueFarms.size();
    int idx = s_farmCycleIdx % count;
    s_farmCycleIdx = (idx + 1) % count;
    char buf[64];
    snprintf(buf, sizeof(buf), "Farmland %d/%d", idx + 1, count);
    TeleportMonarchTo(uniqueFarms[idx], buf);
}
