#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include "build_config.h"
#include "i18n.h"

struct ConfigSettings {
    Lang language = Lang::English;
    int menuKey = VK_F1;
    int mapKey = 'M';
    int staminaKey = 'N';
    int dropCoinsKey = 'C';
    int dropGemsKey = 'G';
    int cutTreesKey = 'T';
    int autoChopKey = 0;         // 0 = Disabled by default
    int buyArcherKey = '1';      // Remote Shop: Buy Archer (Bow)
    int buyWorkerKey = '2';      // Remote Shop: Buy Worker (Hammer)
    int buyFarmerKey = '3';      // Remote Shop: Buy Farmer (Scythe)
    int buyPikeKey   = '4';      // Remote Shop: Buy Pike / Ninja / Javelin
    int buyBarrelKey = '5';      // Remote Shop: Buy Explosive Barrel
    int buyKnightKey = '6';      // Remote Shop: Buy Knight Shield (Keep)
    int buySwordKey  = '7';      // Remote Shop: Buy Iron Sword (Forge)
    int boulderKey   = VK_SPACE; // Launch Catapult Boulder hotkey (0 = Disabled)
    int dropCoinCount = 10;
    int dropGemCount = 2;

    bool enableMinimap = true;
    bool enableStaminaBar = true;
    int  staminaStyle = 0;       // 0=Minimal, 1=RPG, 2=Retro, 3=Dual
    int  staminaPosMode = 0;     // 0=Under Steed, 1=Bottom HUD, 2=Top-Left, 3=Top-Right
    bool showMonitorHud = true;  // Bottom-Left kingdom card HUD
    bool showTopBarHud = true;   // Top-Center status bar HUD (Time, Phase, Day, Season, Coins, Bank, Gems)
    bool use12HourClock = false; // 12-hour AM/PM clock format for Top-Center HUD & Monitor HUD
    bool performanceMode = false; // Trim off-screen particle systems to reduce late-game CPU stutter
    int  topBarKey = VK_F5;      // Hotkey to toggle Top-Center HUD (VK_F4 pairs with Monitor HUD, 0=Disabled)
    float topBarAlpha = 0.35f;   // Top-Center status bar background opacity (0.0 - 0.95)
    bool showNotifications = true; // Bottom-Right on-screen action toasts
    bool alwaysShowCursor = false; // Keep mouse cursor visible in-game for direct map clicking
    bool autoBankOverflow = false; // Auto-deposit overflowing purse coins to Banker vault
    bool autoSweepCoinsToBank = false; // Auto-sweep ground coins to Banker vault
    bool enableHotkeys = true;
    bool boldFont = false;
    bool verboseLogs = false;    // Optional detailed diagnostic logging (menu log only, no toasts)
    float uiScale = 1.0f; // Slider 1.0x - 2.5x (4K / Display Scaling)
    float fontScale = 1.0f; // Standalone Font Scaling 0.8x - 2.5x

    // Movement & Player
    bool godMode = false;
    bool invincibleArmy = false; // Army (Archers, Builders, Knights, etc.) take 0 damage
    bool infiniteStamina = false;
    bool autoGallop = false;      // Auto-gallop while moving without holding Left Shift
    float speedMultiplier = 1.0f; // Slider 0.5x - 10.0x
    int speedIndex = 0;           // Quick cycle index
    float playerSize = 1.0f;      // Slider 0.2x - 3.0x
    float gameSpeed = 1.0f;       // Global timeScale: 0.25x - 3.0x

    // Economy & Cheats
    bool bigBag = false;          // Expanded capacity purse
    int bigBagCapacity = 100;     // 100, 250, 500, 1000
    float coinScale = 0.7f;
    float bagScale = 1.0f;
    bool noToolCooldowns = false;
    bool mountNoCooldown = false;
    bool oneCoinEverything = false;
    int spawnUnitCount = 1;       // Slider 1 - 50
    bool spawnAtCampfire = true;  // Toggle: Campfire vs Monarch
    float coinIncomeMult = 1.0f;  // Passive coin income rate
    float bagDropMult = 1.0f;     // Bag drop rate multiplier
    float campSpawnRateMult = 1.0f; // Beggar camp spawn rate multiplier
    int campMaxVagrants = 2;      // Max vagrants per BeggarCamp (2 = vanilla, up to 20)

    // Artemis Bow
    int artemisArrowCount = 10;
    float artemisRange = 1.0f;
    float artemisDamage = 1.0f;

    // Thor's Hammer
    int thorStrikes = 5;
    float thorRange = 1.0f;
    float thorDamage = 1.0f;
    float thorCooldown = 1.0f;

    // Staff of Ra (Pharaoh Lands)
    int raBeams = 8;
    float raRange = 1.0f;
    float raDamage = 1.0f;
    float raCooldown = 1.0f;

    // Construction & Builders
    bool instantBuild = false;
    bool hyperBuilders = false;
    float builderSpeedMult = 1.0f;
    float builderEfficiency = 1.0f;
    bool largerCamps = false;

    // World / Lab
    bool bloodMoonDisabled = false;
    float dayTimeScale = 1.0f; // 0.10x (10x longer days) to 5.00x (5x faster days), 1.0x = vanilla
    bool indestructibleWalls = false;
    bool autoRepairWalls = false;
    bool lockSummer = false;
    bool clearWeather = false;
    bool coinsStayDry = false;

    // Lab - Unit Boosts
    bool archerFireArrows = false; // Standalone fire arrows toggle
    bool archerFireBoost = false;
    float archerFireRate = 1.6f;
    bool berserkerRage = false;
    bool ninjaSpeedBoost = false;
    bool eliteKnights = false;
    int knightMaxArchers = 10;     // Better Knight: Archer squad limit per knight (4-20, vanilla 4)
    int knightCoinCapacity = 24;   // Better Knight: Coin capacity per knight (5-50, vanilla 5-8)
    int knightShieldHp = 24;       // Better Knight: Shield / HitPoints per knight (5-50)
    bool rapidCitizenHousing = false;

    // Lab - World Boosts
    bool farmOutputBoost = false;
    bool towerFireBoost = false;
    float towerFireRate = 2.0f;
    bool animalSpawnBoost = false;
    bool instantCastle = false;
    bool instantDaySkip = false;
    bool autoChopTrees = false;
    bool markAnyTree = false;
    bool protectCampsWhenClearing = true; // Protect Vagrant camps when clearing forest
    bool protectMerchantCamp = true;      // Protect Merchant camp when clearing forest
    int recruitCap = 0;            // 0 = game default

    // Lab - Ballista
    bool ballistaBoost = false;
    float ballistaReloadMult = 1.0f;
    float ballistaFlightMult = 1.0f;

    // Lab - Catapult
    bool catapultBoost = false;
    bool catapultFireBarrels = false; // Toggle catapult ammo to always fire Fire Barrels
    float catapultReloadMult = 1.0f;
    float catapultFlightMult = 1.0f;
    float spaceBoulderSpeed = 16.0f;

    // Lab - Steed
    bool chargeDmgBoost = false;
    bool autoFeedMount = false;    // Keep current mount permanently well-fed (even in Winter)
    bool autoPayShrines = false;   // Auto-pay nearby coin-cost shrines when riding past
    float buffAuraDuration = 1.0f;

    // Difficulty (Hard Mode)
    float waveMultiplier = 1.0f;
    float enemySpeedMultiplier = 1.0f;
    float portalSpawnRate = 1.0f;  // Fixed: was wrongly bound to builderSpeedMult
    float greedQueenHPScale = 1.0f;
    float directorThreatMult = 1.0f;
    bool noCrownStealing = false;

    // Campaign Settings Persistence
    bool persistAcrossCampaigns = false; // Toggle: Save mod options across campaigns

    // GitHub Auto-Updater
    bool checkUpdatesOnStartup = true;
    bool autoInstallUpdates = false;

#if KE_ENABLE_MUSIC_HUB
    // Music Player (Dev build)
    float musicPitch = 1.0f;         // Playback speed/pitch (0.50x - 2.00x)
    int musicRepeatMode = 0;         // 0=Off, 1=RepeatOne, 2=RepeatAll, 3=Shuffle
    bool musicBlockDirector = false; // Lock music track against Director overrides
    bool musicFavoritesOnly = false; // Continuous/Next/Prev cycle favorites only
    bool musicOnlyMuteSfx = false;   // Use AudioManager.MuteGameSound() snapshot
    bool musicShowToasts = true;     // Toast notification on soundtrack change
    float musicFadeDuration = 0.8f;  // Fade-in duration on track switch (0.0 - 3.0s)
    int musicPlayPauseKey = 0;       // Hotkey for Music Play/Pause (0 = Disabled)
    int musicNextKey = 0;            // Hotkey for Music Next Track (0 = Disabled)
    std::vector<std::string> musicFavorites;
#endif
};

extern ConfigSettings g_config;

void LoadConfig();
void SaveConfig(bool explicitSave = false);
void ApplyConfigPreset(int preset); // 0=QoL Only, 1=Sandbox, 2=Hardcore
bool SaveConfigSlot(int slot);      // slot 1..2
bool LoadConfigSlot(int slot);      // slot 1..2
bool HasConfigSlot(int slot);       // cached slot existence check

#if KE_ENABLE_MUSIC_HUB
// Thread-safe accessors for musicFavorites (used across UI and main game thread)
bool IsMusicFavorite(const std::string& rawName);
bool ToggleMusicFavorite(const std::string& rawName, size_t* outCount = nullptr);
std::vector<std::string> GetMusicFavoritesCopy();
#endif
void MarkConfigDirty();
void CheckDeferredConfigSave();
