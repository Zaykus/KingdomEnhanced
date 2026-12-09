#include "config.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "il2cpp.h"

ConfigSettings g_config;
static char g_iniPath[MAX_PATH] = "KingdomEnhanced.ini";
static SRWLOCK g_configIoLock = SRWLOCK_INIT;
#if KE_ENABLE_MUSIC_HUB
static SRWLOCK g_favVecLock   = SRWLOCK_INIT;

bool IsMusicFavorite(const std::string& rawName) {
    AcquireSRWLockShared(&g_favVecLock);
    bool found = (std::find(g_config.musicFavorites.begin(), g_config.musicFavorites.end(), rawName) != g_config.musicFavorites.end());
    ReleaseSRWLockShared(&g_favVecLock);
    return found;
}

bool ToggleMusicFavorite(const std::string& rawName, size_t* outCount) {
    bool nowFav = false;
    AcquireSRWLockExclusive(&g_favVecLock);
    auto it = std::find(g_config.musicFavorites.begin(), g_config.musicFavorites.end(), rawName);
    if (it != g_config.musicFavorites.end()) {
        g_config.musicFavorites.erase(it);
        nowFav = false;
    } else {
        g_config.musicFavorites.push_back(rawName);
        nowFav = true;
    }
    if (outCount) *outCount = g_config.musicFavorites.size();
    ReleaseSRWLockExclusive(&g_favVecLock);
    return nowFav;
}

std::vector<std::string> GetMusicFavoritesCopy() {
    AcquireSRWLockShared(&g_favVecLock);
    std::vector<std::string> copy = g_config.musicFavorites;
    ReleaseSRWLockShared(&g_favVecLock);
    return copy;
}
#endif

static void GetIniPath() {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    char* slash = strrchr(exe, '\\');
    if (slash) {
        strcpy(slash + 1, "KingdomEnhanced.ini");
        strcpy(g_iniPath, exe);
    }
}

void LoadConfig() {
    GetIniPath();
    char buf[64];

    // Language
    GetPrivateProfileStringA("General", "Language", "English", buf, sizeof(buf), g_iniPath);
    if (_stricmp(buf, "Chinese") == 0) {
        g_config.language = Lang::Chinese;
    } else if (_stricmp(buf, "Korean") == 0) {
        g_config.language = Lang::Korean;
    } else if (_stricmp(buf, "Spanish") == 0 || _stricmp(buf, "Espanol") == 0) {
        g_config.language = Lang::Spanish;
    } else if (_stricmp(buf, "German") == 0 || _stricmp(buf, "Deutsch") == 0) {
        g_config.language = Lang::German;
    } else if (_stricmp(buf, "French") == 0 || _stricmp(buf, "Francais") == 0) {
        g_config.language = Lang::French;
    } else if (_stricmp(buf, "Arabic") == 0 || _stricmp(buf, "ar") == 0) {
        g_config.language = Lang::Arabic;
    } else {
        g_config.language = Lang::English;
    }
    SetLanguage(g_config.language);

    // Keybinds
    g_config.menuKey       = GetPrivateProfileIntA("Keybinds", "MenuKey", VK_F1, g_iniPath);
    g_config.mapKey        = GetPrivateProfileIntA("Keybinds", "MapKey", 'M', g_iniPath);
    g_config.staminaKey    = GetPrivateProfileIntA("Keybinds", "StaminaKey", 'N', g_iniPath);
    g_config.dropCoinsKey  = GetPrivateProfileIntA("Keybinds", "DropCoinsKey", 'C', g_iniPath);
    g_config.dropGemsKey   = GetPrivateProfileIntA("Keybinds", "DropGemsKey", 'G', g_iniPath);
    g_config.cutTreesKey       = GetPrivateProfileIntA("Keybinds", "CutTreesKey", 'T', g_iniPath);
    g_config.autoChopKey       = GetPrivateProfileIntA("Keybinds", "AutoChopKey", 0, g_iniPath);
    g_config.buyArcherKey      = GetPrivateProfileIntA("Keybinds", "BuyArcherKey", '1', g_iniPath);
    g_config.buyWorkerKey      = GetPrivateProfileIntA("Keybinds", "BuyWorkerKey", '2', g_iniPath);
    g_config.buyFarmerKey      = GetPrivateProfileIntA("Keybinds", "BuyFarmerKey", '3', g_iniPath);
    g_config.buyPikeKey        = GetPrivateProfileIntA("Keybinds", "BuyPikeKey", '4', g_iniPath);
    g_config.buyBarrelKey      = GetPrivateProfileIntA("Keybinds", "BuyBarrelKey", '5', g_iniPath);
    g_config.buyKnightKey      = GetPrivateProfileIntA("Keybinds", "BuyKnightKey", '6', g_iniPath);
    g_config.buySwordKey       = GetPrivateProfileIntA("Keybinds", "BuySwordKey", '7', g_iniPath);
    g_config.boulderKey        = GetPrivateProfileIntA("Keybinds", "BoulderKey", VK_SPACE, g_iniPath);
#if KE_ENABLE_MUSIC_HUB
    g_config.musicPlayPauseKey = GetPrivateProfileIntA("Keybinds", "MusicPlayPauseKey", 0, g_iniPath);
    g_config.musicNextKey      = GetPrivateProfileIntA("Keybinds", "MusicNextKey", 0, g_iniPath);
#endif
    g_config.dropCoinCount     = GetPrivateProfileIntA("Keybinds", "DropCoinCount", 10, g_iniPath);
    g_config.dropGemCount  = GetPrivateProfileIntA("Keybinds", "DropGemCount", 2, g_iniPath);

    // Modules
    g_config.enableMinimap    = GetPrivateProfileIntA("Modules", "EnableMinimap", 1, g_iniPath) != 0;
    g_config.enableStaminaBar = GetPrivateProfileIntA("Modules", "EnableStaminaBar", 1, g_iniPath) != 0;
    g_config.staminaStyle     = GetPrivateProfileIntA("Modules", "StaminaStyle", 0, g_iniPath);
    g_config.staminaPosMode   = GetPrivateProfileIntA("Modules", "StaminaPosMode", 0, g_iniPath);
    g_config.showMonitorHud   = GetPrivateProfileIntA("Modules", "ShowMonitorHud", 1, g_iniPath) != 0;
    extern bool g_showMonitorHud;
    g_showMonitorHud = g_config.showMonitorHud;
    g_config.showTopBarHud     = GetPrivateProfileIntA("Modules", "ShowTopBarHud", 1, g_iniPath) != 0;
    g_config.use12HourClock    = GetPrivateProfileIntA("Modules", "Use12HourClock", 0, g_iniPath) != 0;
    g_config.performanceMode   = GetPrivateProfileIntA("Modules", "PerformanceMode", 0, g_iniPath) != 0;
    g_config.topBarKey         = GetPrivateProfileIntA("Keybinds", "TopBarKey", VK_F5, g_iniPath);
    GetPrivateProfileStringA("Modules", "TopBarAlpha", "0.35", buf, sizeof(buf), g_iniPath);
    g_config.topBarAlpha = (float)atof(buf);
    if (g_config.topBarAlpha < 0.0f || g_config.topBarAlpha > 1.0f) g_config.topBarAlpha = 0.35f;
    g_config.showNotifications = GetPrivateProfileIntA("Modules", "ShowNotifications", 1, g_iniPath) != 0;
    g_config.alwaysShowCursor  = GetPrivateProfileIntA("Modules", "AlwaysShowCursor", 0, g_iniPath) != 0;
    g_config.autoBankOverflow  = GetPrivateProfileIntA("Modules", "AutoBankOverflow", 0, g_iniPath) != 0;
    g_config.autoSweepCoinsToBank = GetPrivateProfileIntA("Modules", "AutoSweepCoinsToBank", 0, g_iniPath) != 0;
    g_config.enableHotkeys    = GetPrivateProfileIntA("Modules", "EnableHotkeys", 1, g_iniPath) != 0;
    g_config.boldFont         = GetPrivateProfileIntA("Modules", "BoldFont", 0, g_iniPath) != 0;
    g_config.verboseLogs      = GetPrivateProfileIntA("Modules", "VerboseLogs", 0, g_iniPath) != 0;
    GetPrivateProfileStringA("Modules", "UIScale", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.uiScale = (float)atof(buf);
    if (g_config.uiScale < 0.75f || g_config.uiScale > 3.0f) g_config.uiScale = 1.0f;

    GetPrivateProfileStringA("Modules", "FontScale", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.fontScale = (float)atof(buf);
    if (g_config.fontScale < 0.5f || g_config.fontScale > 3.0f) g_config.fontScale = 1.0f;

    g_config.persistAcrossCampaigns = GetPrivateProfileIntA("Modules", "PersistAcrossCampaigns", 1, g_iniPath) != 0;

    // Cheats
    g_config.godMode        = GetPrivateProfileIntA("Cheats", "GodMode", 0, g_iniPath) != 0;
    g_config.invincibleArmy = GetPrivateProfileIntA("Cheats", "InvincibleArmy", 0, g_iniPath) != 0;
    g_config.infiniteStamina = GetPrivateProfileIntA("Cheats", "InfiniteStamina", 0, g_iniPath) != 0;
    g_config.autoGallop      = GetPrivateProfileIntA("Cheats", "AutoGallop", 0, g_iniPath) != 0;
    g_config.noToolCooldowns = GetPrivateProfileIntA("Cheats", "NoToolCooldowns", 0, g_iniPath) != 0;
    g_config.mountNoCooldown = GetPrivateProfileIntA("Cheats", "MountNoCooldown", 0, g_iniPath) != 0;
    g_config.oneCoinEverything = GetPrivateProfileIntA("Cheats", "OneCoinEverything", 0, g_iniPath) != 0;
    g_config.bigBag          = GetPrivateProfileIntA("Cheats", "BigBag", 0, g_iniPath) != 0;
    g_config.bigBagCapacity  = GetPrivateProfileIntA("Cheats", "BigBagCapacity", 100, g_iniPath);
    if (g_config.bigBagCapacity != 100 && g_config.bigBagCapacity != 250 &&
        g_config.bigBagCapacity != 500 && g_config.bigBagCapacity != 1000) {
        g_config.bigBagCapacity = 100;
    }
    g_config.speedIndex     = GetPrivateProfileIntA("Cheats", "SpeedIndex", 0, g_iniPath);

    GetPrivateProfileStringA("Cheats", "SpeedMultiplier", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.speedMultiplier = (float)atof(buf);
    if (g_config.speedMultiplier < 0.2f || g_config.speedMultiplier > 20.0f) g_config.speedMultiplier = 1.0f;

    GetPrivateProfileStringA("Cheats", "PlayerSize", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.playerSize = (float)atof(buf);
    if (g_config.playerSize < 0.2f || g_config.playerSize > 5.0f) g_config.playerSize = 1.0f;

    GetPrivateProfileStringA("Cheats", "GameSpeed", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.gameSpeed = (float)atof(buf);
    if (g_config.gameSpeed < 0.25f || g_config.gameSpeed > 5.0f) g_config.gameSpeed = 1.0f;

    g_config.spawnUnitCount = GetPrivateProfileIntA("Cheats", "SpawnUnitCount", 1, g_iniPath);
    if (g_config.spawnUnitCount < 1 || g_config.spawnUnitCount > 50) g_config.spawnUnitCount = 1;
    g_config.spawnAtCampfire = GetPrivateProfileIntA("Cheats", "SpawnAtCampfire", 1, g_iniPath) != 0;

    GetPrivateProfileStringA("Cheats", "CoinScale", "0.7", buf, sizeof(buf), g_iniPath);
    g_config.coinScale = (float)atof(buf);
    if (g_config.coinScale < 0.2f || g_config.coinScale > 2.0f) g_config.coinScale = 0.7f;

    GetPrivateProfileStringA("Cheats", "CoinIncomeMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.coinIncomeMult = (float)atof(buf);
    if (g_config.coinIncomeMult < 0.2f || g_config.coinIncomeMult > 10.0f) g_config.coinIncomeMult = 1.0f;

    GetPrivateProfileStringA("Cheats", "BagDropMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.bagDropMult = (float)atof(buf);
    if (g_config.bagDropMult < 0.2f || g_config.bagDropMult > 10.0f) g_config.bagDropMult = 1.0f;

    GetPrivateProfileStringA("Cheats", "CampSpawnRateMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.campSpawnRateMult = (float)atof(buf);
    if (g_config.campSpawnRateMult < 0.2f || g_config.campSpawnRateMult > 10.0f) g_config.campSpawnRateMult = 1.0f;

    g_config.campMaxVagrants = GetPrivateProfileIntA("Cheats", "CampMaxVagrants", 2, g_iniPath);
    if (g_config.campMaxVagrants < 2 || g_config.campMaxVagrants > 20) g_config.campMaxVagrants = 2;

    g_config.artemisArrowCount = GetPrivateProfileIntA("Cheats", "ArtemisArrowCount", 10, g_iniPath);
    if (g_config.artemisArrowCount < 1 || g_config.artemisArrowCount > 100) g_config.artemisArrowCount = 10;

    GetPrivateProfileStringA("Cheats", "ArtemisRange", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.artemisRange = (float)atof(buf);
    if (g_config.artemisRange < 0.2f || g_config.artemisRange > 10.0f) g_config.artemisRange = 1.0f;

    GetPrivateProfileStringA("Cheats", "ArtemisDamage", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.artemisDamage = (float)atof(buf);
    if (g_config.artemisDamage < 0.2f || g_config.artemisDamage > 10.0f) g_config.artemisDamage = 1.0f;

    g_config.thorStrikes = GetPrivateProfileIntA("Cheats", "ThorStrikes", 5, g_iniPath);
    if (g_config.thorStrikes < 1 || g_config.thorStrikes > 50) g_config.thorStrikes = 5;

    GetPrivateProfileStringA("Cheats", "ThorRange", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.thorRange = (float)atof(buf);
    if (g_config.thorRange < 0.2f || g_config.thorRange > 10.0f) g_config.thorRange = 1.0f;

    GetPrivateProfileStringA("Cheats", "ThorDamage", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.thorDamage = (float)atof(buf);
    if (g_config.thorDamage < 0.2f || g_config.thorDamage > 10.0f) g_config.thorDamage = 1.0f;

    GetPrivateProfileStringA("Cheats", "ThorCooldown", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.thorCooldown = (float)atof(buf);
    if (g_config.thorCooldown < 0.05f || g_config.thorCooldown > 5.0f) g_config.thorCooldown = 1.0f;

    g_config.raBeams = GetPrivateProfileIntA("Cheats", "RaBeams", 8, g_iniPath);
    if (g_config.raBeams < 1 || g_config.raBeams > 50) g_config.raBeams = 8;

    GetPrivateProfileStringA("Cheats", "RaRange", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.raRange = (float)atof(buf);
    if (g_config.raRange < 0.2f || g_config.raRange > 10.0f) g_config.raRange = 1.0f;

    GetPrivateProfileStringA("Cheats", "RaDamage", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.raDamage = (float)atof(buf);
    if (g_config.raDamage < 0.2f || g_config.raDamage > 10.0f) g_config.raDamage = 1.0f;

    GetPrivateProfileStringA("Cheats", "RaCooldown", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.raCooldown = (float)atof(buf);
    if (g_config.raCooldown < 0.05f || g_config.raCooldown > 5.0f) g_config.raCooldown = 1.0f;

    // Construction
    g_config.instantBuild  = GetPrivateProfileIntA("Construction", "InstantBuild", 0, g_iniPath) != 0;
    g_config.hyperBuilders = GetPrivateProfileIntA("Construction", "HyperBuilders", 0, g_iniPath) != 0;
    GetPrivateProfileStringA("Construction", "BuilderSpeed", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.builderSpeedMult = (float)atof(buf);
    if (g_config.builderSpeedMult < 0.1f || g_config.builderSpeedMult > 10.0f) g_config.builderSpeedMult = 1.0f;

    GetPrivateProfileStringA("Construction", "BuilderEfficiency", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.builderEfficiency = (float)atof(buf);
    if (g_config.builderEfficiency < 0.001f || g_config.builderEfficiency > 10.0f) g_config.builderEfficiency = 1.0f;
    g_config.largerCamps = GetPrivateProfileIntA("Construction", "LargerCamps", 0, g_iniPath) != 0;

    // Lab & Hard
    g_config.bloodMoonDisabled    = GetPrivateProfileIntA("Lab", "BloodMoonDisabled", 0, g_iniPath) != 0;
    {
        char buf[32] = {};
        GetPrivateProfileStringA("Lab", "DayTimeScale", "1.00", buf, sizeof(buf), g_iniPath);
        g_config.dayTimeScale = std::clamp((float)atof(buf), 0.10f, 5.00f);
    }
    g_config.indestructibleWalls  = GetPrivateProfileIntA("Lab", "IndestructibleWalls", 0, g_iniPath) != 0;
    g_config.autoRepairWalls      = GetPrivateProfileIntA("Lab", "AutoRepairWalls", 0, g_iniPath) != 0;
    g_config.lockSummer           = GetPrivateProfileIntA("Lab", "LockSummer", 0, g_iniPath) != 0;
    g_config.clearWeather         = GetPrivateProfileIntA("Lab", "ClearWeather", 0, g_iniPath) != 0;
    g_config.coinsStayDry         = GetPrivateProfileIntA("Lab", "CoinsStayDry", 0, g_iniPath) != 0;
    g_config.archerFireArrows     = GetPrivateProfileIntA("Lab", "ArcherFireArrows", 0, g_iniPath) != 0;
    g_config.archerFireBoost      = GetPrivateProfileIntA("Lab", "ArcherFireBoost", 0, g_iniPath) != 0;
    GetPrivateProfileStringA("Lab", "ArcherFireRate", "1.6", buf, sizeof(buf), g_iniPath);
    g_config.archerFireRate       = (float)atof(buf);
    if (g_config.archerFireRate < 1.0f || g_config.archerFireRate > 10.0f) g_config.archerFireRate = 1.6f;

    g_config.berserkerRage        = GetPrivateProfileIntA("Lab", "BerserkerRage", 0, g_iniPath) != 0;
    g_config.ninjaSpeedBoost      = GetPrivateProfileIntA("Lab", "NinjaSpeedBoost", 0, g_iniPath) != 0;
    g_config.eliteKnights         = GetPrivateProfileIntA("Lab", "EliteKnights", 0, g_iniPath) != 0;
    g_config.knightMaxArchers     = GetPrivateProfileIntA("Lab", "KnightMaxArchers", 10, g_iniPath);
    if (g_config.knightMaxArchers < 4 || g_config.knightMaxArchers > 20) g_config.knightMaxArchers = 10;
    g_config.knightCoinCapacity   = GetPrivateProfileIntA("Lab", "KnightCoinCapacity", 24, g_iniPath);
    if (g_config.knightCoinCapacity < 5 || g_config.knightCoinCapacity > 50) g_config.knightCoinCapacity = 24;
    g_config.knightShieldHp       = GetPrivateProfileIntA("Lab", "KnightShieldHp", 24, g_iniPath);
    if (g_config.knightShieldHp < 5 || g_config.knightShieldHp > 50) g_config.knightShieldHp = 24;
    g_config.rapidCitizenHousing  = GetPrivateProfileIntA("Lab", "RapidCitizenHousing", 0, g_iniPath) != 0;
    g_config.farmOutputBoost      = GetPrivateProfileIntA("Lab", "FarmOutputBoost", 0, g_iniPath) != 0;
    g_config.towerFireBoost       = GetPrivateProfileIntA("Lab", "TowerFireBoost", 0, g_iniPath) != 0;
    GetPrivateProfileStringA("Lab", "TowerFireRate", "2.0", buf, sizeof(buf), g_iniPath);
    g_config.towerFireRate        = (float)atof(buf);
    if (g_config.towerFireRate < 1.0f || g_config.towerFireRate > 10.0f) g_config.towerFireRate = 2.0f;
    g_config.animalSpawnBoost     = GetPrivateProfileIntA("Lab", "AnimalSpawnBoost", 0, g_iniPath) != 0;
    g_config.instantCastle        = GetPrivateProfileIntA("Lab", "InstantCastle", 0, g_iniPath) != 0;
    g_config.instantDaySkip       = GetPrivateProfileIntA("Lab", "InstantDaySkip", 0, g_iniPath) != 0;
    g_config.autoChopTrees        = GetPrivateProfileIntA("Lab", "AutoChopTrees", 0, g_iniPath) != 0;
    g_config.markAnyTree          = GetPrivateProfileIntA("Lab", "MarkAnyTree", 0, g_iniPath) != 0;
    g_config.protectCampsWhenClearing = GetPrivateProfileIntA("Lab", "ProtectCampsWhenClearing", 1, g_iniPath) != 0;
    g_config.protectMerchantCamp = GetPrivateProfileIntA("Lab", "ProtectMerchantCamp", 1, g_iniPath) != 0;

    g_config.recruitCap = GetPrivateProfileIntA("Lab", "RecruitCap", 0, g_iniPath);

    g_config.ballistaBoost = GetPrivateProfileIntA("Lab", "BallistaBoost", 0, g_iniPath) != 0;
    GetPrivateProfileStringA("Lab", "BallistaReloadMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.ballistaReloadMult = (float)atof(buf);
    if (g_config.ballistaReloadMult < 0.001f || g_config.ballistaReloadMult > 10.0f) g_config.ballistaReloadMult = 1.0f;
    GetPrivateProfileStringA("Lab", "BallistaFlightMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.ballistaFlightMult = (float)atof(buf);
    if (g_config.ballistaFlightMult < 0.1f || g_config.ballistaFlightMult > 10.0f) g_config.ballistaFlightMult = 1.0f;

    g_config.catapultBoost = GetPrivateProfileIntA("Lab", "CatapultBoost", 0, g_iniPath) != 0;
    g_config.catapultFireBarrels = GetPrivateProfileIntA("Lab", "CatapultFireBarrels", 0, g_iniPath) != 0;
    GetPrivateProfileStringA("Lab", "CatapultReloadMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.catapultReloadMult = (float)atof(buf);
    if (g_config.catapultReloadMult < 0.001f || g_config.catapultReloadMult > 10.0f) g_config.catapultReloadMult = 1.0f;
    GetPrivateProfileStringA("Lab", "CatapultFlightMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.catapultFlightMult = (float)atof(buf);
    if (g_config.catapultFlightMult < 0.1f || g_config.catapultFlightMult > 10.0f) g_config.catapultFlightMult = 1.0f;
    GetPrivateProfileStringA("Lab", "SpaceBoulderSpeed", "16.0", buf, sizeof(buf), g_iniPath);
    g_config.spaceBoulderSpeed = (float)atof(buf);
    if (g_config.spaceBoulderSpeed < 5.0f || g_config.spaceBoulderSpeed > 100.0f) g_config.spaceBoulderSpeed = 16.0f;

    g_config.chargeDmgBoost = GetPrivateProfileIntA("Lab", "ChargeDmgBoost", 0, g_iniPath) != 0;
    g_config.autoFeedMount  = GetPrivateProfileIntA("Lab", "AutoFeedMount", 0, g_iniPath) != 0;
    g_config.autoPayShrines = GetPrivateProfileIntA("Lab", "AutoPayShrines", 0, g_iniPath) != 0;
    GetPrivateProfileStringA("Lab", "BuffAuraDuration", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.buffAuraDuration = (float)atof(buf);
    if (g_config.buffAuraDuration < 0.5f || g_config.buffAuraDuration > 30.0f) g_config.buffAuraDuration = 1.0f;

    GetPrivateProfileStringA("Hard", "WaveMultiplier", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.waveMultiplier = (float)atof(buf);
    if (g_config.waveMultiplier < 0.1f || g_config.waveMultiplier > 20.0f) g_config.waveMultiplier = 1.0f;

    GetPrivateProfileStringA("Hard", "EnemySpeedMultiplier", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.enemySpeedMultiplier = (float)atof(buf);
    if (g_config.enemySpeedMultiplier < 0.1f || g_config.enemySpeedMultiplier > 10.0f) g_config.enemySpeedMultiplier = 1.0f;

    GetPrivateProfileStringA("Hard", "PortalSpawnRate", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.portalSpawnRate = (float)atof(buf);
    if (g_config.portalSpawnRate < 0.1f || g_config.portalSpawnRate > 10.0f) g_config.portalSpawnRate = 1.0f;

    GetPrivateProfileStringA("Hard", "GreedQueenHPScale", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.greedQueenHPScale = (float)atof(buf);
    if (g_config.greedQueenHPScale < 0.1f || g_config.greedQueenHPScale > 10.0f) g_config.greedQueenHPScale = 1.0f;

    GetPrivateProfileStringA("Hard", "DirectorThreatMult", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.directorThreatMult = (float)atof(buf);
    if (g_config.directorThreatMult < 0.1f || g_config.directorThreatMult > 30.0f) g_config.directorThreatMult = 1.0f;

    g_config.noCrownStealing = GetPrivateProfileIntA("Hard", "NoCrownStealing", 0, g_iniPath) != 0;

    g_config.checkUpdatesOnStartup = GetPrivateProfileIntA("Updater", "CheckOnStartup", 1, g_iniPath) != 0;
    g_config.autoInstallUpdates    = GetPrivateProfileIntA("Updater", "AutoInstall", 0, g_iniPath) != 0;

#if KE_ENABLE_MUSIC_HUB
    // Music Player
    GetPrivateProfileStringA("Music", "Pitch", "1.0", buf, sizeof(buf), g_iniPath);
    g_config.musicPitch = (float)atof(buf);
    if (g_config.musicPitch < 0.5f || g_config.musicPitch > 2.0f) g_config.musicPitch = 1.0f;

    g_config.musicRepeatMode = GetPrivateProfileIntA("Music", "RepeatMode", 0, g_iniPath);
    if (g_config.musicRepeatMode < 0 || g_config.musicRepeatMode > 3) g_config.musicRepeatMode = 0;

    g_config.musicBlockDirector = GetPrivateProfileIntA("Music", "BlockDirector", 0, g_iniPath) != 0;
    g_config.musicFavoritesOnly = GetPrivateProfileIntA("Music", "FavoritesOnly", 0, g_iniPath) != 0;
    g_config.musicOnlyMuteSfx   = GetPrivateProfileIntA("Music", "MuteSfx", 0, g_iniPath) != 0;
    g_config.musicShowToasts    = GetPrivateProfileIntA("Music", "ShowToasts", 1, g_iniPath) != 0;

    GetPrivateProfileStringA("Music", "FadeDuration", "0.8", buf, sizeof(buf), g_iniPath);
    g_config.musicFadeDuration = (float)atof(buf);
    if (g_config.musicFadeDuration < 0.0f || g_config.musicFadeDuration > 3.0f) g_config.musicFadeDuration = 0.8f;

    std::vector<std::string> parsedFavs;
    char favBuf[8192] = {};
    GetPrivateProfileStringA("Music", "Favorites", "", favBuf, sizeof(favBuf), g_iniPath);
    if (favBuf[0] != '\0') {
        const char* p = favBuf;
        while (*p) {
            const char* bar = strchr(p, '|');
            std::string entry = bar ? std::string(p, bar - p) : std::string(p);
            if (!entry.empty()) parsedFavs.push_back(entry);
            if (!bar) break;
            p = bar + 1;
        }
    }
    AcquireSRWLockExclusive(&g_favVecLock);
    g_config.musicFavorites = std::move(parsedFavs);
    ReleaseSRWLockExclusive(&g_favVecLock);
#endif

    Log("Config loaded from %s", g_iniPath);
}

#include "imgui.h"

static bool s_configDirty = false;
static DWORD s_dirtyTimestamp = 0;

void MarkConfigDirty() {
    s_configDirty = true;
    s_dirtyTimestamp = GetTickCount();
}

void CheckDeferredConfigSave() {
    if (!s_configDirty) return;

    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (ctx) {
        ImGuiIO& io = ImGui::GetIO();
        // Never write to disk while user is actively holding mouse down or dragging a slider
        if (io.MouseDown[0] || ImGui::IsAnyItemActive()) return;
    }

    DWORD now = GetTickCount();
    extern bool g_menuVisible;
    if (!g_menuVisible || (now - s_dirtyTimestamp >= 500)) {
        s_configDirty = false;
        SaveConfig(false);
    }
}

void SaveConfig(bool explicitSave) {
    extern volatile bool g_isExiting;
    static bool s_savedOnExit = false;
    if (g_isExiting) {
        if (s_savedOnExit) return;
        s_savedOnExit = true;
    }

    AcquireSRWLockExclusive(&g_configIoLock);
    s_configDirty = false;
    GetIniPath();
    const char* langStr = "English";
    if (g_config.language == Lang::Chinese) langStr = "Chinese";
    else if (g_config.language == Lang::Korean) langStr = "Korean";
    else if (g_config.language == Lang::Spanish) langStr = "Spanish";
    else if (g_config.language == Lang::German) langStr = "German";
    else if (g_config.language == Lang::French) langStr = "French";
    else if (g_config.language == Lang::Arabic) langStr = "Arabic";

    FILE* f = fopen(g_iniPath, "w");
    if (!f) {
        ReleaseSRWLockExclusive(&g_configIoLock);
        return;
    }

    fprintf(f, "[General]\nLanguage=%s\n\n", langStr);

#if KE_ENABLE_MUSIC_HUB
    fprintf(f, "[Keybinds]\nMenuKey=%d\nMapKey=%d\nStaminaKey=%d\nDropCoinsKey=%d\nDropGemsKey=%d\nCutTreesKey=%d\nAutoChopKey=%d\nTopBarKey=%d\nBuyArcherKey=%d\nBuyWorkerKey=%d\nBuyFarmerKey=%d\nBuyPikeKey=%d\nBuyBarrelKey=%d\nBuyKnightKey=%d\nBuySwordKey=%d\nBoulderKey=%d\nMusicPlayPauseKey=%d\nMusicNextKey=%d\nDropCoinCount=%d\nDropGemCount=%d\n\n",
        g_config.menuKey, g_config.mapKey, g_config.staminaKey,
        g_config.dropCoinsKey, g_config.dropGemsKey, g_config.cutTreesKey, g_config.autoChopKey, g_config.topBarKey,
        g_config.buyArcherKey, g_config.buyWorkerKey, g_config.buyFarmerKey, g_config.buyPikeKey, g_config.buyBarrelKey,
        g_config.buyKnightKey, g_config.buySwordKey, g_config.boulderKey,
        g_config.musicPlayPauseKey, g_config.musicNextKey,
        g_config.dropCoinCount, g_config.dropGemCount);
#else
    fprintf(f, "[Keybinds]\nMenuKey=%d\nMapKey=%d\nStaminaKey=%d\nDropCoinsKey=%d\nDropGemsKey=%d\nCutTreesKey=%d\nAutoChopKey=%d\nTopBarKey=%d\nBuyArcherKey=%d\nBuyWorkerKey=%d\nBuyFarmerKey=%d\nBuyPikeKey=%d\nBuyBarrelKey=%d\nBuyKnightKey=%d\nBuySwordKey=%d\nBoulderKey=%d\nDropCoinCount=%d\nDropGemCount=%d\n\n",
        g_config.menuKey, g_config.mapKey, g_config.staminaKey,
        g_config.dropCoinsKey, g_config.dropGemsKey, g_config.cutTreesKey, g_config.autoChopKey, g_config.topBarKey,
        g_config.buyArcherKey, g_config.buyWorkerKey, g_config.buyFarmerKey, g_config.buyPikeKey, g_config.buyBarrelKey,
        g_config.buyKnightKey, g_config.buySwordKey, g_config.boulderKey,
        g_config.dropCoinCount, g_config.dropGemCount);
#endif

    fprintf(f, "[Modules]\nEnableMinimap=%d\nEnableStaminaBar=%d\nStaminaStyle=%d\nStaminaPosMode=%d\nShowMonitorHud=%d\nShowTopBarHud=%d\nUse12HourClock=%d\nPerformanceMode=%d\nTopBarAlpha=%.2f\nShowNotifications=%d\nAlwaysShowCursor=%d\nAutoBankOverflow=%d\nAutoSweepCoinsToBank=%d\nEnableHotkeys=%d\nBoldFont=%d\nVerboseLogs=%d\nUIScale=%.2f\nFontScale=%.2f\nPersistAcrossCampaigns=%d\n\n",
        g_config.enableMinimap ? 1 : 0,
        g_config.enableStaminaBar ? 1 : 0,
        g_config.staminaStyle,
        g_config.staminaPosMode,
        g_config.showMonitorHud ? 1 : 0,
        g_config.showTopBarHud ? 1 : 0,
        g_config.use12HourClock ? 1 : 0,
        g_config.performanceMode ? 1 : 0,
        g_config.topBarAlpha,
        g_config.showNotifications ? 1 : 0,
        g_config.alwaysShowCursor ? 1 : 0,
        g_config.autoBankOverflow ? 1 : 0,
        g_config.autoSweepCoinsToBank ? 1 : 0,
        g_config.enableHotkeys ? 1 : 0,
        g_config.boldFont ? 1 : 0,
        g_config.verboseLogs ? 1 : 0,
        g_config.uiScale,
        g_config.fontScale,
        g_config.persistAcrossCampaigns ? 1 : 0);

    fprintf(f, "[Cheats]\nGodMode=%d\nInvincibleArmy=%d\nInfiniteStamina=%d\nAutoGallop=%d\nNoToolCooldowns=%d\nMountNoCooldown=%d\nOneCoinEverything=%d\nBigBag=%d\nBigBagCapacity=%d\nSpeedIndex=%d\nSpeedMultiplier=%.2f\nPlayerSize=%.2f\nGameSpeed=%.2f\nSpawnUnitCount=%d\nSpawnAtCampfire=%d\nCoinScale=%.2f\nCoinIncomeMult=%.2f\nBagDropMult=%.2f\nCampSpawnRateMult=%.2f\nCampMaxVagrants=%d\nArtemisArrowCount=%d\nArtemisRange=%.2f\nArtemisDamage=%.2f\nThorStrikes=%d\nThorRange=%.2f\nThorDamage=%.2f\nThorCooldown=%.2f\nRaBeams=%d\nRaRange=%.2f\nRaDamage=%.2f\nRaCooldown=%.2f\n\n",
        g_config.godMode ? 1 : 0,
        g_config.invincibleArmy ? 1 : 0,
        g_config.infiniteStamina ? 1 : 0,
        g_config.autoGallop ? 1 : 0,
        g_config.noToolCooldowns ? 1 : 0,
        g_config.mountNoCooldown ? 1 : 0,
        g_config.oneCoinEverything ? 1 : 0,
        g_config.bigBag ? 1 : 0,
        g_config.bigBagCapacity,
        g_config.speedIndex,
        g_config.speedMultiplier,
        g_config.playerSize,
        g_config.gameSpeed,
        g_config.spawnUnitCount,
        g_config.spawnAtCampfire ? 1 : 0,
        g_config.coinScale,
        g_config.coinIncomeMult,
        g_config.bagDropMult,
        g_config.campSpawnRateMult,
        g_config.campMaxVagrants,
        g_config.artemisArrowCount,
        g_config.artemisRange,
        g_config.artemisDamage,
        g_config.thorStrikes,
        g_config.thorRange,
        g_config.thorDamage,
        g_config.thorCooldown,
        g_config.raBeams,
        g_config.raRange,
        g_config.raDamage,
        g_config.raCooldown);

    fprintf(f, "[Construction]\nInstantBuild=%d\nHyperBuilders=%d\nBuilderSpeed=%.2f\nBuilderEfficiency=%.2f\nLargerCamps=%d\n\n",
        g_config.instantBuild ? 1 : 0,
        g_config.hyperBuilders ? 1 : 0,
        g_config.builderSpeedMult,
        g_config.builderEfficiency,
        g_config.largerCamps ? 1 : 0);

    fprintf(f, "[Lab]\nBloodMoonDisabled=%d\nDayTimeScale=%.2f\nIndestructibleWalls=%d\nAutoRepairWalls=%d\nLockSummer=%d\nClearWeather=%d\nCoinsStayDry=%d\nArcherFireArrows=%d\nArcherFireBoost=%d\nArcherFireRate=%.2f\nBerserkerRage=%d\nNinjaSpeedBoost=%d\nEliteKnights=%d\nKnightMaxArchers=%d\nKnightCoinCapacity=%d\nKnightShieldHp=%d\nRapidCitizenHousing=%d\nFarmOutputBoost=%d\nTowerFireBoost=%d\nTowerFireRate=%.2f\nAnimalSpawnBoost=%d\nInstantCastle=%d\nInstantDaySkip=%d\nAutoChopTrees=%d\nMarkAnyTree=%d\nProtectCampsWhenClearing=%d\nProtectMerchantCamp=%d\nRecruitCap=%d\nBallistaBoost=%d\nBallistaReloadMult=%.2f\nBallistaFlightMult=%.2f\nCatapultBoost=%d\nCatapultFireBarrels=%d\nCatapultReloadMult=%.2f\nCatapultFlightMult=%.2f\nSpaceBoulderSpeed=%.1f\nChargeDmgBoost=%d\nAutoFeedMount=%d\nAutoPayShrines=%d\nBuffAuraDuration=%.2f\n\n",
        g_config.bloodMoonDisabled ? 1 : 0,
        g_config.dayTimeScale,
        g_config.indestructibleWalls ? 1 : 0,
        g_config.autoRepairWalls ? 1 : 0,
        g_config.lockSummer ? 1 : 0,
        g_config.clearWeather ? 1 : 0,
        g_config.coinsStayDry ? 1 : 0,
        g_config.archerFireArrows ? 1 : 0,
        g_config.archerFireBoost ? 1 : 0,
        g_config.archerFireRate,
        g_config.berserkerRage ? 1 : 0,
        g_config.ninjaSpeedBoost ? 1 : 0,
        g_config.eliteKnights ? 1 : 0,
        g_config.knightMaxArchers,
        g_config.knightCoinCapacity,
        g_config.knightShieldHp,
        g_config.rapidCitizenHousing ? 1 : 0,
        g_config.farmOutputBoost ? 1 : 0,
        g_config.towerFireBoost ? 1 : 0,
        g_config.towerFireRate,
        g_config.animalSpawnBoost ? 1 : 0,
        g_config.instantCastle ? 1 : 0,
        g_config.instantDaySkip ? 1 : 0,
        g_config.autoChopTrees ? 1 : 0,
        g_config.markAnyTree ? 1 : 0,
        g_config.protectCampsWhenClearing ? 1 : 0,
        g_config.protectMerchantCamp ? 1 : 0,
        g_config.recruitCap,
        g_config.ballistaBoost ? 1 : 0,
        g_config.ballistaReloadMult,
        g_config.ballistaFlightMult,
        g_config.catapultBoost ? 1 : 0,
        g_config.catapultFireBarrels ? 1 : 0,
        g_config.catapultReloadMult,
        g_config.catapultFlightMult,
        g_config.spaceBoulderSpeed,
        g_config.chargeDmgBoost ? 1 : 0,
        g_config.autoFeedMount ? 1 : 0,
        g_config.autoPayShrines ? 1 : 0,
        g_config.buffAuraDuration);

    fprintf(f, "[Updater]\nCheckOnStartup=%d\nAutoInstall=%d\n\n",
        g_config.checkUpdatesOnStartup ? 1 : 0,
        g_config.autoInstallUpdates ? 1 : 0);

#if KE_ENABLE_MUSIC_HUB
    std::vector<std::string> favCopy = GetMusicFavoritesCopy();
    std::string favJoined;
    for (size_t i = 0; i < favCopy.size(); i++) {
        if (i > 0) favJoined += '|';
        favJoined += favCopy[i];
    }
    fprintf(f, "[Music]\nPitch=%.2f\nRepeatMode=%d\nBlockDirector=%d\nFavoritesOnly=%d\nMuteSfx=%d\nShowToasts=%d\nFadeDuration=%.2f\nFavorites=%s\n\n",
        g_config.musicPitch,
        g_config.musicRepeatMode,
        g_config.musicBlockDirector ? 1 : 0,
        g_config.musicFavoritesOnly ? 1 : 0,
        g_config.musicOnlyMuteSfx ? 1 : 0,
        g_config.musicShowToasts ? 1 : 0,
        g_config.musicFadeDuration,
        favJoined.c_str());
#endif

    fprintf(f, "[Hard]\nWaveMultiplier=%.2f\nEnemySpeedMultiplier=%.2f\nPortalSpawnRate=%.2f\nGreedQueenHPScale=%.2f\nDirectorThreatMult=%.2f\nNoCrownStealing=%d\n",
        g_config.waveMultiplier,
        g_config.enemySpeedMultiplier,
        g_config.portalSpawnRate,
        g_config.greedQueenHPScale,
        g_config.directorThreatMult,
        g_config.noCrownStealing ? 1 : 0);

    fclose(f);
    ReleaseSRWLockExclusive(&g_configIoLock);
    if (explicitSave) {
        LogAction("Config", LogType::Success, "Saved settings to %s (Lang=%s, Bold=%s, Scale=%.2fx, Font=%.2fx)", g_iniPath, langStr, g_config.boldFont ? "ON" : "OFF", g_config.uiScale, g_config.fontScale);
    }
}

static bool s_slotChecked[3] = { false, false, false };
static bool s_slotExists[3]  = { false, false, false };

static bool BuildSlotIniPath(int slot, char* outBuf, size_t outCap) {
    if (slot < 1 || slot > 2 || !outBuf || outCap < 32) return false;
    if (!g_iniPath[0]) GetIniPath();
    char dir[MAX_PATH];
    strncpy_s(dir, sizeof(dir), g_iniPath, _TRUNCATE);
    char* slash = strrchr(dir, '\\');
    if (!slash) return false;
    *(slash + 1) = '\0';
    snprintf(outBuf, outCap, "%sKingdomEnhanced_Slot%d.ini", dir, slot);
    return true;
}

bool HasConfigSlot(int slot) {
    if (slot < 1 || slot > 2) return false;
    if (!s_slotChecked[slot]) {
        char path[MAX_PATH];
        if (BuildSlotIniPath(slot, path, sizeof(path))) {
            DWORD attr = GetFileAttributesA(path);
            s_slotExists[slot] = (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
        }
        s_slotChecked[slot] = true;
    }
    return s_slotExists[slot];
}

bool SaveConfigSlot(int slot) {
    char slotPath[MAX_PATH];
    if (!BuildSlotIniPath(slot, slotPath, sizeof(slotPath))) return false;
    SaveConfig(false);
    AcquireSRWLockExclusive(&g_configIoLock);
    BOOL ok = CopyFileA(g_iniPath, slotPath, FALSE);
    ReleaseSRWLockExclusive(&g_configIoLock);
    if (ok) {
        s_slotExists[slot] = true;
        s_slotChecked[slot] = true;
        LogAction("Config", LogType::Success, "Saved custom config to Slot %d", slot);
        return true;
    }
    LogAction("Config", LogType::Error, "Failed to save custom config to Slot %d", slot);
    return false;
}

bool LoadConfigSlot(int slot) {
    char slotPath[MAX_PATH];
    if (!BuildSlotIniPath(slot, slotPath, sizeof(slotPath))) return false;
    if (!HasConfigSlot(slot)) return false;
    AcquireSRWLockExclusive(&g_configIoLock);
    BOOL ok = CopyFileA(slotPath, g_iniPath, FALSE);
    ReleaseSRWLockExclusive(&g_configIoLock);
    if (!ok) {
        LogAction("Config", LogType::Error, "Failed to load custom config from Slot %d", slot);
        return false;
    }
    LoadConfig();
    LogAction("Config", LogType::Info, "Loaded custom config from Slot %d", slot);
    return true;
}

static void ResetGameplayConfigForPreset() {
    // Player & Survival
    g_config.godMode = false;
    g_config.infiniteStamina = false;
    g_config.invincibleArmy = false;
    g_config.noToolCooldowns = false;
    g_config.mountNoCooldown = false;
    g_config.speedMultiplier = 1.0f;
    g_config.gameSpeed = 1.0f;
    g_config.playerSize = 1.0f;
    g_config.autoGallop = false;

    // Economy
    g_config.bigBag = false;
    g_config.bigBagCapacity = 100;
    g_config.oneCoinEverything = false;
    g_config.coinIncomeMult = 1.0f;
    g_config.bagDropMult = 1.0f;
    g_config.autoBankOverflow = false;
    g_config.autoSweepCoinsToBank = false;
    g_config.coinsStayDry = false;
    g_config.farmOutputBoost = false;

    // Builders & World
    g_config.instantBuild = false;
    g_config.hyperBuilders = false;
    g_config.builderSpeedMult = 1.0f;
    g_config.builderEfficiency = 1.0f;
    g_config.largerCamps = false;
    g_config.campMaxVagrants = 2;
    g_config.campSpawnRateMult = 1.0f;
    g_config.bloodMoonDisabled = false;
    g_config.dayTimeScale = 1.0f;
    g_config.indestructibleWalls = false;
    g_config.autoRepairWalls = false;
    g_config.lockSummer = false;
    g_config.clearWeather = false;
    g_config.instantDaySkip = false;
    g_config.autoChopTrees = false;
    g_config.markAnyTree = false;
    g_config.rapidCitizenHousing = false;
    g_config.animalSpawnBoost = false;
    g_config.recruitCap = 0;

    // Army & Siege
    g_config.archerFireArrows = false;
    g_config.archerFireBoost = false;
    g_config.archerFireRate = 1.6f;
    g_config.towerFireBoost = false;
    g_config.towerFireRate = 2.0f;
    g_config.berserkerRage = false;
    g_config.ninjaSpeedBoost = false;
    g_config.eliteKnights = false;
    g_config.ballistaBoost = false;
    g_config.ballistaReloadMult = 1.0f;
    g_config.ballistaFlightMult = 1.0f;
    g_config.catapultBoost = false;
    g_config.catapultFireBarrels = false;
    g_config.catapultReloadMult = 1.0f;
    g_config.catapultFlightMult = 1.0f;
    g_config.chargeDmgBoost = false;
    g_config.autoFeedMount = false;
    g_config.autoPayShrines = false;
    g_config.buffAuraDuration = 1.0f;

    // Hard Mode
    g_config.waveMultiplier = 1.0f;
    g_config.enemySpeedMultiplier = 1.0f;
    g_config.portalSpawnRate = 1.0f;
    g_config.greedQueenHPScale = 1.0f;
    g_config.directorThreatMult = 1.0f;
    g_config.noCrownStealing = false;
}

void ApplyConfigPreset(int preset) {
    ResetGameplayConfigForPreset();
    if (preset == 0) {
        // QoL Only: clean vanilla difficulty with helpful HUD & QoL tweaks
        g_config.enableMinimap = true;
        g_config.enableStaminaBar = true;
        g_config.showTopBarHud = true;
        g_config.autoGallop = true;
        g_config.autoBankOverflow = true;
        g_config.coinsStayDry = true;
        g_config.protectCampsWhenClearing = true;
        g_config.protectMerchantCamp = true;
        LogAction("Preset", LogType::Success, "Applied preset: QoL Only");
    } else if (preset == 1) {
        // Sandbox / God Mode: full creative & power toggles
        g_config.godMode = true;
        g_config.infiniteStamina = true;
        g_config.invincibleArmy = true;
        g_config.noToolCooldowns = true;
        g_config.mountNoCooldown = true;
        g_config.speedMultiplier = 2.0f;
        g_config.autoGallop = true;
        g_config.bigBag = true;
        g_config.bigBagCapacity = 500;
        g_config.oneCoinEverything = true;
        g_config.autoBankOverflow = true;
        g_config.autoSweepCoinsToBank = true;
        g_config.coinsStayDry = true;
        g_config.farmOutputBoost = true;
        g_config.instantBuild = true;
        g_config.indestructibleWalls = true;
        g_config.archerFireArrows = true;
        g_config.eliteKnights = true;
        g_config.rapidCitizenHousing = true;
        g_config.animalSpawnBoost = true;
        g_config.chargeDmgBoost = true;
        LogAction("Preset", LogType::Success, "Applied preset: Sandbox");
    } else if (preset == 2) {
        // Hardcore Challenge: zero player cheats, tougher Greed waves
        g_config.waveMultiplier = 2.0f;
        g_config.enemySpeedMultiplier = 1.35f;
        g_config.portalSpawnRate = 1.5f;
        g_config.greedQueenHPScale = 2.0f;
        g_config.directorThreatMult = 1.5f;
        LogAction("Preset", LogType::Success, "Applied preset: Hardcore");
    }
    SaveConfig(false);
}
