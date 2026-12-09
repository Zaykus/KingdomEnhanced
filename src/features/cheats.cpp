#include "cheats.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <unordered_map>
#include <utility>
#include <algorithm>
#include "build_config.h"
#include "il2cpp.h"
#include "config.h"
#include "MinHook.h"
#include "menu.h"
#include "hard.h"
#include "lab.h"
#if KE_ENABLE_MUSIC_HUB
#include "music_player.h"
#endif


static void* g_currentPlayer = nullptr;
static void* g_playerMovers[2] = { nullptr, nullptr };
static void* g_playerFootMover = nullptr;
static void* g_playerSteedMover = nullptr;
static const float kSpeedSteps[] = { 1.0f, 1.5f, 2.0f, 3.0f, 5.0f };

static std::vector<std::function<void()>> g_actions;
static SRWLOCK g_actionLock = SRWLOCK_INIT;

void QueueAction(std::function<void()> act) {
    if (!act) return;
    AcquireSRWLockExclusive(&g_actionLock);
    g_actions.push_back(act);
    ReleaseSRWLockExclusive(&g_actionLock);
}

// Types and Method Pointers
typedef void (*t_PlayerUpdate)(void* self, const void* mi);
static t_PlayerUpdate o_PlayerUpdate = nullptr;

typedef void* (*t_SpawnCurrency)(int type, Vector3 pos, Quaternion rot, void* parent, const void* mi);
typedef void  (*t_Drop)(void* self, void* dropper, Vector2 force, Vector2 offset, int policy,
                        bool switchToAnyPlayer, bool syncReceipt, bool notDropperTarget, const void* mi);
static t_SpawnCurrency fn_SpawnCurrency = nullptr;
static t_Drop          fn_Drop = nullptr;
static void *mi_SpawnCurrency = nullptr, *mi_Drop = nullptr;

// Boulder types
typedef Vector2 (*t_GetProjectileForce)(Vector2 shooter, Vector2 target, float angle, float* distance,
                                        float gravity, const void* mi);
typedef void  (*t_Launch)(void* self, Vector2 force, void* launcher, const void* mi);
typedef int   (*t_GetDirection)(void* mover, const void* mi);
typedef void* (*t_GetRigidbody)(void* self, const void* mi);
typedef float (*t_GetGravityScale)(void* rb, const void* mi);
typedef Vector2 (*t_GetGravity)(const void* mi);

static t_GetProjectileForce fn_ProjForce = nullptr;
static t_Launch fn_Launch = nullptr;
static t_GetDirection fn_GetDirection = nullptr;
static t_GetRigidbody fn_GetRigidbody = nullptr;
static t_GetGravityScale fn_GravityScale = nullptr;
static t_GetGravity fn_Gravity = nullptr;

static void *mi_ProjForce = nullptr, *mi_Launch = nullptr;
static void *mi_GetDirection = nullptr, *mi_GetRigidbody = nullptr, *mi_GravityScale = nullptr, *mi_Gravity = nullptr;

static void *g_typeBoulderData = nullptr, *g_typeLaunchable = nullptr, *g_typeEnemy = nullptr, *g_typePortal = nullptr;
static void *g_typeBeggar = nullptr, *g_typeArcher = nullptr, *g_typeKnight = nullptr;

static size_t off_wallet = 0, off_capacity = 0, off_playerMover = 0, off_playerSteed = 0, off_steedMover = 0;
static size_t off_steedStamina = 0, off_steedTired = 0, off_steedWellFed = 0;
static size_t off_bdBoulder = 0, off_launchedByEnemies = 0;
static void* g_typeCatapult = nullptr;
static size_t off_catapultBoulderPrefab = 0, off_catapultBoulderData = 0;
static size_t off_prevDir = 0;

// Speed & Direction hooks
typedef void (*t_SetSpeed1)(void* mover, float speed, const void* mi);
typedef void (*t_SetSpeed2)(void* mover, float speed, int dir, const void* mi);
typedef void (*t_SetDirection)(void* mover, int dir, const void* mi);
static t_SetSpeed1 o_SetSpeed1 = nullptr;
static t_SetSpeed2 o_SetSpeed2 = nullptr, o_ForceSetSpeed = nullptr;
static t_SetDirection o_SetDirection = nullptr;

static int s_lastPlayerDirection = 1;

static std::unordered_map<void*, bool> s_moverEnemyCache;

static float CurrentSpeedMul(void* mover) {
    if (!mover) return 1.0f;
    if (mover == g_playerMovers[0] || mover == g_playerMovers[1] || mover == g_playerFootMover || mover == g_playerSteedMover) {
        if (!IsUnityObjectAlive(mover)) return 1.0f;
        // When mounted, the Steed component's walkSpeed and runSpeed are already directly multiplied.
        // Returning 1.0f for the steed's mover prevents compound double-multiplication (mult * mult)!
        if (mover == g_playerSteedMover) {
            return 1.0f;
        }
        // Only scale speed for the monarch moving on foot (unmounted)
        if (g_config.speedMultiplier > 0.1f && g_config.speedMultiplier != 1.0f)
            return g_config.speedMultiplier;
        return 1.0f;
    }
    if (g_config.enemySpeedMultiplier > 0.1f && g_config.enemySpeedMultiplier != 1.0f) {
        auto it = s_moverEnemyCache.find(mover);
        bool isEnemy = false;
        if (it != s_moverEnemyCache.end()) {
            isEnemy = it->second;
        } else {
            if (!IsUnityObjectAlive(mover)) return 1.0f;
            if (g_typeEnemy && fn_get_gameObject && fn_GetComponent) {
                void* go = fn_get_gameObject(mover, mi_get_gameObject);
                isEnemy = (IsUnityObjectAlive(go) && fn_GetComponent(go, g_typeEnemy, mi_GetComponent) != nullptr);
            }
            if (s_moverEnemyCache.size() > 512) s_moverEnemyCache.clear();
            s_moverEnemyCache[mover] = isEnemy;
        }
        if (isEnemy) return g_config.enemySpeedMultiplier;
    }
    return 1.0f;
}

volatile bool g_isGamePlaying = false;
volatile bool g_isExiting = false;

static void hk_SetSpeed1(void* m, float s, const void* mi) {
    if (!o_SetSpeed1) return;
    if (g_isExiting) { o_SetSpeed1(m, s, mi); return; }
    o_SetSpeed1(m, s * CurrentSpeedMul(m), mi);
}
static void hk_SetSpeed2(void* m, float s, int d, const void* mi) {
    if (!o_SetSpeed2) return;
    if (m && (m == g_playerMovers[0] || m == g_playerMovers[1])) {
        if (d < 0) s_lastPlayerDirection = -1;
        else if (d > 0) s_lastPlayerDirection = 1;
    }
    if (g_isExiting) { o_SetSpeed2(m, s, d, mi); return; }
    o_SetSpeed2(m, s * CurrentSpeedMul(m), d, mi);
}
static void hk_ForceSetSpeed(void* m, float s, int d, const void* mi) {
    if (!o_ForceSetSpeed) return;
    if (m && (m == g_playerMovers[0] || m == g_playerMovers[1])) {
        if (d < 0) s_lastPlayerDirection = -1;
        else if (d > 0) s_lastPlayerDirection = 1;
    }
    if (g_isExiting) { o_ForceSetSpeed(m, s, d, mi); return; }
    o_ForceSetSpeed(m, s * CurrentSpeedMul(m), d, mi);
}
static void hk_SetDirection(void* m, int d, const void* mi) {
    if (m && (m == g_playerMovers[0] || m == g_playerMovers[1])) {
        if (d < 0) s_lastPlayerDirection = -1;
        else if (d > 0) s_lastPlayerDirection = 1;
    }
    if (o_SetDirection) o_SetDirection(m, d, mi);
}

// God Mode Hooks (Zero Damage, Zero Coin Loss, Zero Crown Loss)
typedef void (*t_PlayerOnReceiveDamage)(void* self, int dmgMult, void* damager, int dmgSrc, const void* mi);
static t_PlayerOnReceiveDamage o_PlayerOnReceiveDamage = nullptr;
static void hk_PlayerOnReceiveDamage(void* self, int dmgMult, void* damager, int dmgSrc, const void* mi) {
    if (g_config.godMode) {
        return; // Immunity to all damage and coin drops
    }
    if (o_PlayerOnReceiveDamage) o_PlayerOnReceiveDamage(self, dmgMult, damager, dmgSrc, mi);
}

typedef void (*t_LoseCrown)(void* self, Vector2 force, bool playSound, bool overrideInvuln, const void* mi);
static t_LoseCrown o_LoseCrown = nullptr;
static void hk_LoseCrown(void* self, Vector2 force, bool playSound, bool overrideInvuln, const void* mi) {
    if (g_config.godMode) {
        return; // Monarch crown can never be dropped or lost in God Mode
    }
    if (o_LoseCrown) o_LoseCrown(self, force, playSound, overrideInvuln, mi);
}

// Wallet & CurrencyBag hooks for Big Bag
// NOTE: Never override Wallet.CanGrabCurrency / get_CanGrabCoins / AllowCollect.
// The game disables grabbing while paying so the coin you drop onto a payable is
// not re-sucked into the purse. Forcing it on breaks building and paying.
typedef void (*t_WalletAwake)(void* self, const void* mi);
typedef void (*t_WalletStart)(void* self, const void* mi);
static t_WalletAwake o_WalletAwake = nullptr;
static t_WalletStart o_WalletStart = nullptr;

// Property methods & fields on Wallet for TotalCapacity, payTaxesAbove, and DebugDisableTaxes
static void*  s_mi_get_TotalCapacity = nullptr;
static void*  s_mi_set_TotalCapacity = nullptr;
static void*  s_mi_set_DebugDisableTaxes = nullptr;
static size_t s_off_payTaxesAbove = 0;
static bool   s_walletCapMethodsInited = false;

// Static cached pointers for prefabs and active weapons across features
static void* s_cachedBowPrefab = nullptr;
static void* s_cachedHammerPrefab = nullptr;
void* s_cachedShieldPrefab = nullptr;
static void* s_cachedPikePrefab = nullptr;
static void* s_cachedKatanaPrefab = nullptr;
static void* s_cachedScythePrefab = nullptr;
static void* s_cachedJavelinPrefab = nullptr;
static void* s_cachedPapyrusPrefab = nullptr;
static void* s_cachedBoulderPrefab = nullptr;
static void* s_cachedWeaponPrefabs[13] = { nullptr };
static void* s_currentWeaponGo = nullptr;
static void* s_currentWeaponComp = nullptr;
static void* s_currentWeaponIbra = nullptr;
static int   s_currentWeaponType = 0;

static int s_cachedBiomeIndex = -1;

static int ComputeActiveBiomeIndex() {
    EnsureAttached();
    static void*  s_cHolder = nullptr;
    static void*  s_fInst = nullptr;
    static void*  s_miGetInst = nullptr;
    static size_t s_offCurBiomeData = 0;
    static size_t s_offBName = 0;
    static void*  s_miGetBiomeIndex = nullptr;
    static size_t s_offBiomeIdx = 0;
    static bool   s_biomeReflInited = false;
    if (!s_biomeReflInited) {
        s_cHolder = FindClass("Assembly-CSharp", "", "BiomeHolder");
        if (s_cHolder) {
            s_fInst = il2cpp_class_get_field_from_name ? il2cpp_class_get_field_from_name(s_cHolder, "inst") : nullptr;
            s_miGetInst = FindMethod(s_cHolder, "get_Inst", 0);
            s_offCurBiomeData = FieldOffset(s_cHolder, "<curBiomeData>k__BackingField");
            if (!s_offCurBiomeData) s_offCurBiomeData = FieldOffset(s_cHolder, "curBiomeData");
            if (!s_offCurBiomeData) s_offCurBiomeData = FieldOffset(s_cHolder, "_curBiomeData");
            s_miGetBiomeIndex = FindMethod(s_cHolder, "get_BiomeIndex", 0);
            s_offBiomeIdx = FieldOffset(s_cHolder, "<BiomeIndex>k__BackingField");
            if (!s_offBiomeIdx) s_offBiomeIdx = FieldOffset(s_cHolder, "biomeIndex");
            if (!s_offBiomeIdx) s_offBiomeIdx = FieldOffset(s_cHolder, "_biomeIndex");
        }
        void* cBData = FindClass("Assembly-CSharp", "", "BiomeData");
        if (cBData) s_offBName = FieldOffset(cBData, "blockName");
        s_biomeReflInited = true;
    }
    if (!s_cHolder) return 0;

    void* holder = nullptr;
    if (s_fInst && il2cpp_field_static_get_value) {
        il2cpp_field_static_get_value(s_fInst, &holder);
    }
    if (!holder && s_miGetInst) {
        typedef void* (*t_GetInst)(const void*);
        void* fn = MethodPtr(s_miGetInst);
        if (fn) holder = ((t_GetInst)fn)(s_miGetInst);
    }
    if (!IsUnityObjectAlive(holder)) return 0;

    // 1. Authoritative check via curBiomeData.blockName first (zero heap allocs)
    if (s_offCurBiomeData && s_offBName) {
        void* bData = *(void**)((char*)holder + s_offCurBiomeData);
        if (IsValidUserPointer(bData)) {
            void* str = *(void**)((char*)bData + s_offBName);
            if (IsValidUserPointer(str)) {
                int slen = *(int*)((char*)str + 0x10);
                if (slen > 0 && slen < 64) {
                    wchar_t wbuf[64];
                    memcpy(wbuf, (const wchar_t*)((char*)str + 0x14), slen * sizeof(wchar_t));
                    wbuf[slen] = L'\0';
                    if (wcsstr(wbuf, L"Norse") || wcsstr(wbuf, L"norse")) return 3;
                    if (wcsstr(wbuf, L"Egypt") || wcsstr(wbuf, L"egypt") || wcsstr(wbuf, L"Pharaoh") || wcsstr(wbuf, L"pharaoh")) return 6;
                    if (wcsstr(wbuf, L"Greece") || wcsstr(wbuf, L"greece") || wcsstr(wbuf, L"Olympus")) return 5;
                    if (wcsstr(wbuf, L"Deadlands") || wcsstr(wbuf, L"deadlands")) return 2;
                    if (wcsstr(wbuf, L"Bamboo") || wcsstr(wbuf, L"Shogun") || wcsstr(wbuf, L"shogun")) return 1;
                    if (wcsstr(wbuf, L"80s")) return 4;
                    if (wcsstr(wbuf, L"Oak") || wcsstr(wbuf, L"Birch") || wcsstr(wbuf, L"Medieval")) return 0;
                }
            }
        }
    }

    // 2. Fallback to BiomeHolder.get_BiomeIndex (direct MethodPtr, zero boxing)
    if (s_miGetBiomeIndex) {
        typedef int (*t_GetBI)(void*, const void*);
        void* fn = MethodPtr(s_miGetBiomeIndex);
        if (fn) return ((t_GetBI)fn)(holder, s_miGetBiomeIndex);
    }
    if (s_offBiomeIdx) {
        return *(int*)((char*)holder + s_offBiomeIdx);
    }
    return 0;
}

int GetActiveBiomeIndex() {
    if (s_cachedBiomeIndex != -1) return s_cachedBiomeIndex;
    return 0;
}

void ResetCheatsToVanilla() {
    g_config.godMode = false;
    g_config.invincibleArmy = false;
    g_config.infiniteStamina = false;
    g_config.mountNoCooldown = false;
    g_config.noToolCooldowns = false;
    g_config.autoChopTrees = false;
    g_config.bigBag = false;
    g_config.autoBankOverflow = false;
    g_config.autoSweepCoinsToBank = false;
    g_config.speedMultiplier = 1.0f;
    g_config.speedIndex = 0;
    g_config.playerSize = 1.0f;
    g_config.gameSpeed = 1.0f;
    g_config.coinIncomeMult = 1.0f;
    g_config.bagDropMult = 1.0f;
    g_config.instantBuild = false;
    g_config.hyperBuilders = false;
    g_config.builderSpeedMult = 1.0f;
    g_config.builderEfficiency = 1.0f;
    g_config.largerCamps = false;
    g_config.clearWeather = false;
    g_config.coinsStayDry = false;
    g_config.bloodMoonDisabled = false;
    g_config.indestructibleWalls = false;
    g_config.autoRepairWalls = false;
    g_config.lockSummer = false;
    g_config.archerFireArrows = false;
    g_config.archerFireBoost = false;
    g_config.archerFireRate = 1.6f;
    g_config.berserkerRage = false;
    g_config.ninjaSpeedBoost = false;
    g_config.eliteKnights = false;
    g_config.rapidCitizenHousing = false;
    g_config.farmOutputBoost = false;
    g_config.towerFireBoost = false;
    g_config.towerFireRate = 2.0f;
    g_config.animalSpawnBoost = false;
    g_config.instantCastle = false;
    g_config.instantDaySkip = false;
    g_config.recruitCap = 0;
    g_config.ballistaBoost = false;
    g_config.ballistaReloadMult = 1.0f;
    g_config.ballistaFlightMult = 1.0f;
    g_config.catapultBoost = false;
    g_config.catapultReloadMult = 1.0f;
    g_config.catapultFlightMult = 1.0f;
    g_config.chargeDmgBoost = false;
    g_config.buffAuraDuration = 1.0f;
    g_config.campSpawnRateMult = 1.0f;
    g_config.waveMultiplier = 1.0f;
    g_config.directorThreatMult = 1.0f;
    g_config.enemySpeedMultiplier = 1.0f;
    g_config.portalSpawnRate = 1.0f;
    g_config.greedQueenHPScale = 1.0f;
    g_config.noCrownStealing = false;
    ResetBankCache();
}

// Vanilla wallet defaults:
// In pure vanilla KTC, TotalCapacity is 42, and payTaxesAbove is ~34.
// Coins can be held up to TotalCapacity, but excess above payTaxesAbove naturally spills/drops on the ground!
static int   s_vanillaCapacity = 42;
static int   s_vanillaTaxesAbove = 34;
static void* s_lastWallet = nullptr;
static bool  s_capOverridden = false;

static void EnsureWalletCapacityMethods() {
    if (s_walletCapMethodsInited) return;
    void* cWallet = FindClass("Assembly-CSharp", "", "Wallet");
    if (cWallet) {
        s_mi_get_TotalCapacity = FindMethod(cWallet, "get_TotalCapacity", 0);
        s_mi_set_TotalCapacity = FindMethod(cWallet, "set_TotalCapacity", 1);
        s_mi_set_DebugDisableTaxes = FindMethod(cWallet, "set_DebugDisableTaxes", 1);

        s_off_payTaxesAbove = FieldOffset(cWallet, "payTaxesAbove");
        if (!s_off_payTaxesAbove) s_off_payTaxesAbove = FieldOffset(cWallet, "_payTaxesAbove");
        if (!s_off_payTaxesAbove) s_off_payTaxesAbove = FieldOffset(cWallet, "<payTaxesAbove>k__BackingField");
    }
    s_walletCapMethodsInited = true;
}

static int GetBigBagCapacity() {
    int c = g_config.bigBagCapacity;
    if (c < 50) c = 50;
    if (c > 1000) c = 1000;
    return c;
}

void ApplyBagLimits() {
    // Note: CurrencyBag.OVERFLOW_LIMIT must NOT be overwritten with arbitrary large numbers.
    // In Kingdom Two Crowns, CurrencyBag visual pool is fixed at ~42 slots.
    // Setting OVERFLOW_LIMIT > 42 causes out-of-bounds exceptions that crash CurrencyBag
    // and cause the coin purse to vanish from the screen.
    // The capacity expansion is handled 100% cleanly via Wallet.TotalCapacity.
}

static int ReadWalletCapacityField(void* wallet) {
    if (!IsUnityObjectAlive(wallet)) return 0;
    EnsureWalletCapacityMethods();
    if (s_mi_get_TotalCapacity) {
        typedef int (*t_get_Cap)(void*, const void*);
        int val = ((t_get_Cap)MethodPtr(s_mi_get_TotalCapacity))(wallet, s_mi_get_TotalCapacity);
        if (val > 0) return val;
    }
    if (off_capacity) return *(int*)((char*)wallet + off_capacity);
    return 0;
}

void SetWalletCapacity(void* wallet, int cap) {
    if (!IsUnityObjectAlive(wallet) || cap <= 0) return;
    EnsureWalletCapacityMethods();
    if (s_mi_set_TotalCapacity) {
        void* args[1] = { &cap };
        void* exc = nullptr;
        il2cpp_runtime_invoke(s_mi_set_TotalCapacity, wallet, args, &exc);
    }
    if (off_capacity) {
        *(int*)((char*)wallet + off_capacity) = cap;
    }
}

static void SetWalletTaxState(void* wallet, int taxesAbove, bool disableTaxes) {
    if (!IsUnityObjectAlive(wallet)) return;
    EnsureWalletCapacityMethods();
    if (s_off_payTaxesAbove && taxesAbove > 0) {
        *(int*)((char*)wallet + s_off_payTaxesAbove) = taxesAbove;
    }
    if (s_mi_set_DebugDisableTaxes) {
        void* args[1] = { &disableTaxes };
        void* exc = nullptr;
        il2cpp_runtime_invoke(s_mi_set_DebugDisableTaxes, wallet, args, &exc);
    }
}

void SetWalletCapacity1000(void* wallet) {
    SetWalletCapacity(wallet, GetBigBagCapacity());
}

static void DoDropCoins(int count);

static int ReadWalletCoins(void* wallet) {
    if (!wallet || !IsUnityObjectAlive(wallet)) return 0;
    static void* s_mi_Coins = nullptr;
    static bool s_inited = false;
    if (!s_inited) {
        void* cWallet = FindClass("Assembly-CSharp", "", "Wallet");
        if (cWallet) s_mi_Coins = FindMethod(cWallet, "get_Coins", 0);
        s_inited = true;
    }
    if (s_mi_Coins) {
        typedef int (*t_get_Coins)(void*, const void*);
        return ((t_get_Coins)MethodPtr(s_mi_Coins))(wallet, s_mi_Coins);
    }
    return 0;
}

static void RemoveWalletCoins(void* wallet, int count) {
    if (!wallet || !IsUnityObjectAlive(wallet) || count <= 0) return;
    static void* s_mi_Remove = nullptr;
    static void* s_mi_Coins = nullptr;
    static void* s_mi_setCoins = nullptr;
    static bool s_inited = false;
    if (!s_inited) {
        void* cWallet = FindClass("Assembly-CSharp", "", "Wallet");
        if (cWallet) {
            s_mi_Remove = FindMethod(cWallet, "RemoveCurrency", 2);
            s_mi_Coins = FindMethod(cWallet, "get_Coins", 0);
            s_mi_setCoins = FindMethod(cWallet, "set_Coins", 1);
        }
        s_inited = true;
    }
    if (s_mi_Remove) {
        int curType = 0; // Coins
        void* rArgs[2] = { &curType, &count };
        il2cpp_runtime_invoke(s_mi_Remove, wallet, rArgs, nullptr);
    } else if (s_mi_Coins && s_mi_setCoins) {
        typedef int (*t_get_Coins)(void*, const void*);
        int cur = ((t_get_Coins)MethodPtr(s_mi_Coins))(wallet, s_mi_Coins);
        int rem = cur > count ? cur - count : 0;
        void* sArgs[1] = { &rem };
        il2cpp_runtime_invoke(s_mi_setCoins, wallet, sArgs, nullptr);
    }
}

// Single source of truth for capacity. Clean fallback to vanilla defaults when disabled.
static void ApplyWalletState(void* wallet) {
    if (!IsUnityObjectAlive(wallet)) return;

    EnsureWalletCapacityMethods();

    if (wallet != s_lastWallet) {
        // New wallet instance (new run / island / reload)
        s_lastWallet = wallet;
        s_capOverridden = false;

        // Capture true initial vanilla thresholds if present
        if (s_off_payTaxesAbove) {
            int initTax = *(int*)((char*)wallet + s_off_payTaxesAbove);
            if (initTax >= 25 && initTax <= 45) s_vanillaTaxesAbove = initTax;
        }
        int initCap = ReadWalletCapacityField(wallet);
        if (initCap >= 80 && initCap <= 200) s_vanillaCapacity = initCap;
    }

    // In vanilla KTC, Wallet.TotalCapacity is 100 (pickup ceiling so TryToGrabCurrency never blocks),
    // while the physical bag holds ~38-42 coins before overflowing via CurrencyBag.CurrencyFell.
    int vanillaPickupCeiling = (s_vanillaCapacity >= 80 && s_vanillaCapacity <= 200) ? s_vanillaCapacity : 100;
    int safeTax = (s_vanillaTaxesAbove >= 25 && s_vanillaTaxesAbove <= 45) ? s_vanillaTaxesAbove : 34;
    int targetCap = g_config.bigBag ? GetBigBagCapacity() : 38;

    static int s_lastTargetCap = -1;
    static bool s_lastBigBagState = false;
    static void* s_lastCheckedWallet = nullptr;

    // Fast path: If wallet, targetCap, and bigBag state have not changed, return in 0ns!
    if (wallet == s_lastCheckedWallet && targetCap == s_lastTargetCap && g_config.bigBag == s_lastBigBagState && s_capOverridden == g_config.bigBag) {
        return;
    }
    s_lastCheckedWallet = wallet;
    s_lastBigBagState = g_config.bigBag;

    // Downsizing / toggle-off overflow coin drop: physically scatter excess coins onto the ground
    if (s_lastTargetCap != -1 && targetCap < s_lastTargetCap) {
        int curCoins = ReadWalletCoins(wallet);
        if (curCoins > targetCap) {
            int excess = curCoins - targetCap;
            if (excess > 0) {
                RemoveWalletCoins(wallet, excess);
                DoDropCoins(excess);
                LogAction("Wallet", LogType::Action, "Wallet capacity reduced to %d: %d overflowing coins dropped onto the ground!", targetCap, excess);
            }
        }
    }
    s_lastTargetCap = targetCap;

    int cur = ReadWalletCapacityField(wallet);

    if (g_config.bigBag) {
        int want = GetBigBagCapacity();
        // Give TotalCapacity +500 pickup headroom above `want` so Wallet.TryToGrabCurrency
        // (_currencyAmount < TotalCapacity) ALWAYS returns true and sucks up coins from the ground
        // even when the bag is full, allowing excess coins above `want` to spill out like native bag!
        int headroomCap = want + 500;
        if (cur != headroomCap || !s_capOverridden) {
            SetWalletCapacity(wallet, headroomCap);
            SetWalletTaxState(wallet, want, false);
            s_capOverridden = true;
        }
    } else {
        // When Big Bag is disabled, ONLY restore vanilla capacity if WE were the ones who overrode it!
        // If the player has another wallet/purse mod installed, we leave their custom capacity completely untouched.
        if (s_capOverridden) {
            SetWalletCapacity(wallet, vanillaPickupCeiling);
            SetWalletTaxState(wallet, safeTax, false);
            s_capOverridden = false;
        }
    }
}

// ── Task 155 & 186: Bag Coin Scaling & Native Overflow Spillover ───────────────
static float GetBagCoinScale() {
    if (!g_config.bigBag) return 1.0f;
    if (g_config.bigBagCapacity <= 100) return 0.55f;
    if (g_config.bigBagCapacity <= 250) return 0.40f;
    if (g_config.bigBagCapacity <= 500) return 0.30f;
    return 0.22f; // 1000 capacity
}

static void ApplyCoinScale(void* bagCurrencyObj) {
    if (!bagCurrencyObj || !IsUnityObjectAlive(bagCurrencyObj) || !fn_get_transform) return;
    static void* s_cTransform = nullptr;
    static void* s_miSetScale = nullptr;
    if (!s_cTransform) {
        s_cTransform = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
        if (s_cTransform) s_miSetScale = FindMethod(s_cTransform, "set_localScale", 1);
    }
    if (s_miSetScale) {
        typedef void (*t_set_sc)(void*, Vector3, const void*);
        t_set_sc fnSetSc = (t_set_sc)MethodPtr(s_miSetScale);
        if (fnSetSc) {
            void* tr = fn_get_transform(bagCurrencyObj, mi_get_transform);
            if (tr && IsUnityObjectAlive(tr)) {
                float s = GetBagCoinScale();
                Vector3 vScale{ s, s, 1.0f };
                fnSetSc(tr, vScale, s_miSetScale);
            }
        }
    }
}

typedef void (*t_BagCurrResetVisuals)(void* self, bool backLayer, int nthCoin, bool stack, const void* mi);
static t_BagCurrResetVisuals o_BagCurrResetVisuals = nullptr;

static void hk_BagCurrResetVisuals(void* self, bool backLayer, int nthCoin, bool stack, const void* mi) {
    if (o_BagCurrResetVisuals) o_BagCurrResetVisuals(self, backLayer, nthCoin, stack, mi);
    if (!g_config.bigBag || !self || g_isExiting || !g_isGamePlaying) return;
    ApplyCoinScale(self);
}

static DWORD s_lastBagSpillTick = 0;

typedef void (*t_CurrencyFell)(void* self, void* currencyObj, const void* mi);
static t_CurrencyFell o_CurrencyFell = nullptr;

static void hk_CurrencyFell(void* self, void* currencyObj, const void* mi) {
    if (g_isExiting || !g_isGamePlaying) {
        if (o_CurrencyFell) o_CurrencyFell(self, currencyObj, mi);
        return;
    }
    // Note: Do NOT intercept currencyObj here for auto-bank overflow, because CurrencyFell
    // also fires when the player pays coins to buildings or crafts tools!
    if (g_config.bigBag) {
        void* wallet = GetPlayerWallet();
        int curCoins = wallet ? ReadWalletCoins(wallet) : 0;
        int want = GetBigBagCapacity();
        if (curCoins > want) {
            // Bag is full (curCoins > want): let the extra coin natively spill out of the bag!
            s_lastBagSpillTick = GetTickCount();
            if (o_CurrencyFell) o_CurrencyFell(self, currencyObj, mi);
            return;
        }
        // Bag is not full yet (curCoins <= want): suppress premature physical spillover!
        return;
    }
    if (o_CurrencyFell) o_CurrencyFell(self, currencyObj, mi);
}

void UpdateActiveBagCoinsScale() {
    static void* s_typeBagCurr = nullptr;
    if (!s_typeBagCurr) {
        void* c = FindClass("Assembly-CSharp", "", "BagCurrency");
        if (c) s_typeBagCurr = il2cpp_type_get_object(il2cpp_class_get_type(c));
    }
    if (s_typeBagCurr && fn_FindAll) {
        void* arr = fn_FindAll(s_typeBagCurr, mi_FindAll);
        if (arr) {
            unsigned count = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < count; i++) {
                if (items[i]) ApplyCoinScale(items[i]);
            }
        }
    }
}

void RefreshWalletCapacity() {
    void* w = GetPlayerWallet();
    if (w) ApplyWalletState(w);
    UpdateActiveBagCoinsScale();
}

static void hk_WalletAwake(void* self, const void* mi) {
    if (o_WalletAwake) o_WalletAwake(self, mi);
}

static void hk_WalletStart(void* self, const void* mi) {
    if (o_WalletStart) o_WalletStart(self, mi);
}

static void ResetWalletCache() {
    s_lastWallet = nullptr;
    s_capOverridden = false;
}

static bool s_exitedToMenu = false;

// Lifecycle Hooks (Graceful Exit & State Transition)
typedef void (*t_OnButtonSaveAndQuit)(void*, const void*);
static t_OnButtonSaveAndQuit o_OnButtonSaveAndQuit = nullptr;
static void hk_OnButtonSaveAndQuit(void* self, const void* mi) {
    Log("Lifecycle: Player triggered Menu.OnButtonSaveAndQuit. Returning to main menu...");
    g_isGamePlaying = false;
    s_exitedToMenu = true;
    SaveConfig();

    if (o_OnButtonSaveAndQuit) o_OnButtonSaveAndQuit(self, mi);
}

typedef void (*t_OnApplicationQuit)(void*, const void*);
static t_OnApplicationQuit o_OnApplicationQuit = nullptr;
static void hk_OnApplicationQuit(void* self, const void* mi) {
    Log("Lifecycle: ApplicationManager.OnApplicationQuit called. Preparing clean shutdown...");
    g_isExiting = true;
    g_isGamePlaying = false;
    SaveConfig();

    // Spawn safety watchdog thread: if Unity or IL2CPP GC hangs during teardown, cleanly terminate process
    HANDLE hWatchdog = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
        Sleep(1200); // 1.2s grace period for Unity save writes
        Log("Lifecycle: Exit watchdog timer expired - forcing clean process termination");
        TerminateProcess(GetCurrentProcess(), 0);
        return 0;
    }, nullptr, 0, nullptr);
    if (hWatchdog) CloseHandle(hWatchdog);

    if (o_OnApplicationQuit) o_OnApplicationQuit(self, mi);

    Sleep(200);
    Log("Lifecycle: ApplicationManager.OnApplicationQuit completed - exiting process");
    TerminateProcess(GetCurrentProcess(), 0);
}

// Forward declarations for main-thread background feature updates
void UpdateMinimapData();
void UpdateStaminaData();
void UpdateMonitorData();
void UpdateSpawnerAvailability();
#include "menu.h"
// (uses TAB_IDX_SPAWNER from menu.h)
extern bool g_mapVisible;
extern bool g_menuVisible;

static std::atomic<float> s_liveMonarchX{0.0f};
float GetLiveMonarchX() {
    return s_liveMonarchX.load(std::memory_order_relaxed);
}

static void UpdateAutoRepairWalls();
static void UpdateAutoPayShrines();

// Player.Update hook
static size_t s_offWalkSpeed = 0, s_offRunSpeed = 0;
static size_t s_offDisableSwitching = 0, s_offBlockPayment = 0;
static bool s_steedSpeedInited = false;
static void* s_lastSteed = nullptr;
static float s_origWalk = 0.0f;
static float s_origRun = 0.0f;
static std::unordered_map<void*, std::pair<float, float>> s_steedBaseSpeeds;

static void ResetSteedSpeedCache() {
    s_moverEnemyCache.clear();
    if (s_lastSteed && IsUnityObjectAlive(s_lastSteed)) {
        if (s_origWalk > 0.0f && s_offWalkSpeed) *(float*)((char*)s_lastSteed + s_offWalkSpeed) = s_origWalk;
        if (s_origRun > 0.0f && s_offRunSpeed)   *(float*)((char*)s_lastSteed + s_offRunSpeed)  = s_origRun;
    }
    s_lastSteed = nullptr;
    s_origWalk = 0.0f;
    s_origRun = 0.0f;
    s_steedBaseSpeeds.clear();
}

static void UpdateLargerBeggarCamps();
static void hk_PlayerUpdate(void* self, const void* mi) {
    if (g_isExiting) return;
    o_PlayerUpdate(self, mi);
    if (!self || g_isExiting) {
        g_isGamePlaying = false;
        return;
    }

    int gameState = GetGameState();
    if (!IsGamePlaying()) {
        // Game.State: Menu = 4 (in-game pause menu), SailingAway = 32, WaitingForP2 = 2048, SelectingP2Appearance = 4096.
        // Only mark s_exitedToMenu when actually leaving gameplay (Loading=0, Intro=1, Quitting=512, or no Game instance),
        // NOT when opening the in-game pause menu!
        bool isPauseOrTransient = (gameState == 4 || gameState == 32 || gameState == 2048 || gameState == 4096);
        if (g_isGamePlaying && !isPauseOrTransient) {
            s_exitedToMenu = true;
        }
        g_isGamePlaying = false;
        if (!isPauseOrTransient) {
            g_currentPlayer = nullptr;
            g_playerMovers[0] = nullptr;
            g_playerMovers[1] = nullptr;
            g_playerFootMover = nullptr;
            g_playerSteedMover = nullptr;
        }
#if KE_ENABLE_MUSIC_HUB
        UpdateMusicPlayer();
#endif
        return;
    }

    g_isGamePlaying = true;

    // In co-op / multiplayer, ensure Player 2 does not hijack kingdom-level singletons or oscillate state
    void* mainPlayer = GetCurrentPlayer();
    if (mainPlayer && self != mainPlayer) {
        if (off_playerMover) {
            void* p2Mover = *(void**)((char*)self + off_playerMover);
            if (p2Mover) g_playerMovers[1] = p2Mover;
        }
        return;
    }

    static void* s_lastPlayerSelf = nullptr;
    static int s_lastBiomeIndex = -1;
    static DWORD s_lastBiomeCheckTick = 0;
    static DWORD s_lastIslandTravelLogTick = 0;
    static DWORD s_worldLoadGraceUntil = 0;
    DWORD nowTick = GetTickCount();

    if (self != s_lastPlayerSelf || s_cachedBiomeIndex == -1 || nowTick - s_lastBiomeCheckTick >= 1000) {
        s_lastBiomeCheckTick = nowTick;
        s_cachedBiomeIndex = ComputeActiveBiomeIndex();
    }
    int curBiome = s_cachedBiomeIndex;

    if (self != s_lastPlayerSelf || s_exitedToMenu || (s_lastBiomeIndex != -1 && curBiome != s_lastBiomeIndex)) {
        bool campaignChanged = s_exitedToMenu || (s_lastBiomeIndex != -1 && curBiome != s_lastBiomeIndex);
        bool playerChanged = (s_lastPlayerSelf != nullptr && self != s_lastPlayerSelf);
        s_exitedToMenu = false;
        s_lastPlayerSelf = self;
        s_lastBiomeIndex = curBiome;
        s_worldLoadGraceUntil = nowTick + 1200; // Defer background FindAll updaters until world/HUD load settles
        g_currentPlayer = self;
        g_playerMovers[0] = nullptr;
        g_playerFootMover = nullptr;
        g_playerSteedMover = nullptr;

        // Cleanly wipe cached prefabs and weapon state
        memset(s_cachedWeaponPrefabs, 0, sizeof(s_cachedWeaponPrefabs));
        s_cachedBowPrefab = nullptr;
        s_cachedHammerPrefab = nullptr;
        extern void* s_cachedShieldPrefab;
        s_cachedShieldPrefab = nullptr;
        s_cachedPikePrefab = nullptr;
        s_cachedKatanaPrefab = nullptr;
        s_cachedScythePrefab = nullptr;
        s_cachedJavelinPrefab = nullptr;
        s_cachedPapyrusPrefab = nullptr;
        s_cachedBoulderPrefab = nullptr;
        s_currentWeaponType = 0;
        s_currentWeaponGo = nullptr;
        s_currentWeaponComp = nullptr;
        s_currentWeaponIbra = nullptr;

        ResetWalletCache();
        ResetSteedSpeedCache();
        ResetBankCache();
        extern void ResetDroppableCurrencyCache();
        ResetDroppableCurrencyCache();
        extern void ResetSpawnerCaches();
        ResetSpawnerCaches();
        extern void ResetLabTransitionCaches();
        ResetLabTransitionCaches();
        extern void ResetHardModeCaches();
        ResetHardModeCaches();
        SetAutoChopTrees(g_config.autoChopTrees);
        LogVerbose("WORLD", "Session transition: biome=%d campaignChanged=%d playerChanged=%d self=%p",
                   curBiome, campaignChanged ? 1 : 0, playerChanged ? 1 : 0, self);

        if (campaignChanged) {
            if (!g_config.persistAcrossCampaigns) {
                ResetCheatsToVanilla();
                LogAction("Campaign", LogType::Action, "Session changed. Reset mod options to safe defaults.");
            } else {
                LogAction("Campaign", LogType::Info, "Biome %d session loaded. Mod options preserved.", curBiome);
            }
        } else if (playerChanged) {
            if (nowTick - s_lastIslandTravelLogTick >= 10000) {
                s_lastIslandTravelLogTick = nowTick;
                LogAction("Campaign", LogType::Info, "Island travel complete. Mod options preserved.");
            }
        }
    }
    if (s_lastBiomeIndex == -1) s_lastBiomeIndex = curBiome;

    g_currentPlayer = self;
    if (fn_get_transform && fn_get_position) {
        void* tr = fn_get_transform(self, mi_get_transform);
        if (tr) {
            Vector3 monarchPos = fn_get_position(tr, mi_get_position);
            s_liveMonarchX.store(monarchPos.x, std::memory_order_relaxed);
        }
    }

    // Optimized: Refresh live monitor data only when visible
    extern bool g_showMonitorHud;
    if (g_mapVisible || g_menuVisible || g_showMonitorHud) {
        UpdateMonitorData();
    }
    if (g_config.enableStaminaBar) {
        UpdateStaminaData();
    }
    if (g_menuVisible && GetActiveTab() == TAB_IDX_SPAWNER) {
        UpdateSpawnerAvailability();
    }
#if KE_ENABLE_MUSIC_HUB
    UpdateMusicPlayer();
#endif

    static DWORD lastBuilderTick = 0;
    static int s_tickPhase = 0;
    if (nowTick >= s_worldLoadGraceUntil && nowTick - lastBuilderTick >= 250) {
        lastBuilderTick = nowTick;
        int phase = (s_tickPhase++) & 3;
        if (phase == 0) {
            extern void UpdateBuilderBuffs();
            UpdateBuilderBuffs();
            UpdateInstantBuild();
            extern void DoLabDayTick();
            DoLabDayTick();
        } else if (phase == 1) {
            extern void UpdateBallistaBoost();
            UpdateBallistaBoost();
            extern void UpdateCatapultBoost();
            UpdateCatapultBoost();
            extern void UpdateEliteKnights();
            UpdateEliteKnights();
            extern void UpdateLabUnitAndWorldBuffs();
            UpdateLabUnitAndWorldBuffs();
            UpdateAutoRepairWalls();
            UpdateAutoPayShrines();
        } else if (phase == 2) {
            extern void UpdateCampSpawnRate();
            UpdateCampSpawnRate();
            UpdateLargerBeggarCamps();
            extern void UpdateHardDifficulty();
            UpdateHardDifficulty();
        } else {
            extern void DoLabWeatherTick();
            DoLabWeatherTick();
            extern void DoLabSeasonTick();
            DoLabSeasonTick();
            if (IsBankUnlocked()) {
                if (g_config.autoSweepCoinsToBank) {
                    static DWORD s_lastAutoSweepTick = 0;
                    DWORD nowSweep = GetTickCount();
                    if (nowSweep - s_lastAutoSweepTick >= 2000) {
                        s_lastAutoSweepTick = nowSweep;
                        SweepGroundCoinsToBank(true);
                    }
                }
                // Continuous self-healing sync between Castle vault and Banker stash
                static DWORD s_lastBankSyncTick = 0;
                DWORD nowBank = GetTickCount();
                if (nowBank - s_lastBankSyncTick >= 1000) {
                    s_lastBankSyncTick = nowBank;
                    GetBankVaultCoins();
                }
            }
        }
    }

    // Drain queued actions on the Unity main thread
    std::vector<std::function<void()>> localActions;
    AcquireSRWLockExclusive(&g_actionLock);
    if (!g_actions.empty()) {
        localActions.swap(g_actions);
    }
    ReleaseSRWLockExclusive(&g_actionLock);

    for (auto& act : localActions) {
        if (act) act();
    }

    // Track mover for player speed scaling
    void* mover = nullptr;
    void* steed = nullptr;
    void* steedMover = nullptr;
    void* footMover = nullptr;
    if (off_playerSteed) {
        steed = *(void**)((char*)self + off_playerSteed);
        if (IsUnityObjectAlive(steed) && off_steedMover) {
            steedMover = *(void**)((char*)steed + off_steedMover);
        }
    }
    if (off_playerMover) {
        footMover = *(void**)((char*)self + off_playerMover);
    }
    g_playerSteedMover = IsUnityObjectAlive(steedMover) ? steedMover : nullptr;
    g_playerFootMover  = IsUnityObjectAlive(footMover) ? footMover : nullptr;
    mover = g_playerSteedMover ? g_playerSteedMover : g_playerFootMover;
    if (IsUnityObjectAlive(mover)) {
        g_playerMovers[0] = mover;
    } else {
        g_playerMovers[0] = nullptr;
    }

    // Mount movement speed scaling & Switch Lock Clearance
    if (!s_steedSpeedInited) {
        void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
        if (cSteed) {
            s_offWalkSpeed = FieldOffset(cSteed, "walkSpeed");
            s_offRunSpeed = FieldOffset(cSteed, "runSpeed");
            s_offDisableSwitching = FieldOffset(cSteed, "disableSteedSwitching");
            s_offBlockPayment     = FieldOffset(cSteed, "blockClientPayment");
            s_steedSpeedInited = (s_offWalkSpeed != 0 && s_offRunSpeed != 0);
        }
    }

    if (IsUnityObjectAlive(steed)) {
        if (s_offDisableSwitching) *(bool*)((char*)steed + s_offDisableSwitching) = false;
        if (s_offBlockPayment)     *(bool*)((char*)steed + s_offBlockPayment) = false;

        if (s_steedSpeedInited) {
            if (steed != s_lastSteed) {
                // Restore previous mount's original walkSpeed and runSpeed before switching!
                if (s_lastSteed && IsUnityObjectAlive(s_lastSteed)) {
                    if (s_origWalk > 0.0f) *(float*)((char*)s_lastSteed + s_offWalkSpeed) = s_origWalk;
                    if (s_origRun > 0.0f)  *(float*)((char*)s_lastSteed + s_offRunSpeed)  = s_origRun;
                }

                s_lastSteed = steed;
                auto it = s_steedBaseSpeeds.find(steed);
                if (it != s_steedBaseSpeeds.end() && it->second.first > 0.0f && it->second.second > 0.0f) {
                    s_origWalk = it->second.first;
                    s_origRun  = it->second.second;
                } else {
                    s_origWalk = *(float*)((char*)steed + s_offWalkSpeed);
                    s_origRun  = *(float*)((char*)steed + s_offRunSpeed);
                    if (s_origWalk > 0.0f && s_origRun > 0.0f) {
                        s_steedBaseSpeeds[steed] = { s_origWalk, s_origRun };
                    }
                }
                LogVerbose("MOUNT", "Switched steed %p (base walk=%.2f, run=%.2f)", steed, s_origWalk, s_origRun);
            }

            float mult = g_config.speedMultiplier;
            if (mult <= 0.1f) mult = 1.0f;
            if (g_config.autoGallop) {
                // Auto-gallop while moving: walk at full gallop speed without holding Left Shift
                if (s_origWalk > 0.0f && s_origRun > 0.0f) *(float*)((char*)steed + s_offWalkSpeed) = s_origRun * mult;
                if (s_origRun > 0.0f)                      *(float*)((char*)steed + s_offRunSpeed)  = s_origRun * mult;
            } else {
                // Keep walkSpeed at vanilla when mult >= 1.0f so walking animation is never skipped into gallop;
                // apply speedMultiplier to runSpeed (and scale walkSpeed only when slowing below 1.0x).
                if (s_origWalk > 0.0f) *(float*)((char*)steed + s_offWalkSpeed) = (mult < 1.0f) ? (s_origWalk * mult) : s_origWalk;
                if (s_origRun > 0.0f)  *(float*)((char*)steed + s_offRunSpeed)  = s_origRun * mult;
            }

            // Auto-Feed Mount: keep current mount permanently Well-Fed (even in Winter/deep forest)
            if (g_config.autoFeedMount) {
                static void*  s_miGetWellFed = nullptr;
                static void*  s_miSetWellFed = nullptr;
                static size_t s_offWellFedDur = 0;
                static size_t s_offTiredTimer = 0;
                static bool   s_feedInited = false;
                if (!s_feedInited) {
                    void* cSt = FindClass("Assembly-CSharp", "", "Steed");
                    if (cSt) {
                        s_miGetWellFed  = FindMethod(cSt, "get_WellFedTimer", 0);
                        s_miSetWellFed  = FindMethod(cSt, "set_WellFedTimer", 1);
                        s_offWellFedDur = FieldOffset(cSt, "wellFedDuration");
                        s_offTiredTimer = FieldOffset(cSt, "_tiredTimer");
                    }
                    s_feedInited = true;
                }
                if (s_miSetWellFed) {
                    typedef float (*t_GetWF)(void*, const void*);
                    typedef void  (*t_SetWF)(void*, float, const void*);
                    float dur = s_offWellFedDur ? *(float*)((char*)steed + s_offWellFedDur) : 30.0f;
                    if (dur < 10.0f || dur > 600.0f) dur = 30.0f;
                    float curWf = 0.0f;
                    if (s_miGetWellFed) {
                        void* fnG = MethodPtr(s_miGetWellFed);
                        if (fnG) curWf = ((t_GetWF)fnG)(steed, s_miGetWellFed);
                    }
                    if (curWf < dur * 0.5f) {
                        void* fnS = MethodPtr(s_miSetWellFed);
                        if (fnS) ((t_SetWF)fnS)(steed, dur, s_miSetWellFed);
                    }
                    if (s_offTiredTimer) {
                        float* pT = (float*)((char*)steed + s_offTiredTimer);
                        if (*pT > 0.0f) *pT = 0.0f;
                    }
                }
            }
        }
    }

    // Defer one-time steed unblock & dedup scan by 1.5s after player/session load so it never stacks onto frame 1!
    static void* s_lastSteedScanPlayer = nullptr;
    static DWORD s_pendingSteedScanAt = 0;
    if (self != s_lastSteedScanPlayer) {
        s_lastSteedScanPlayer = self;
        s_pendingSteedScanAt = nowTick + 1500;
    }
    if (s_pendingSteedScanAt != 0 && nowTick >= s_pendingSteedScanAt) {
        s_pendingSteedScanAt = 0;
        extern void DeduplicateAndScanMounts();
        DeduplicateAndScanMounts();
        static void* tSteed = nullptr;
        if (!tSteed) {
            void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
            if (cSteed) tSteed = il2cpp_type_get_object(il2cpp_class_get_type(cSteed));
        }
        if (tSteed && fn_FindAll) {
            void* arr = fn_FindAll(tSteed, mi_FindAll);
            if (arr) {
                unsigned sn = il2cpp_array_length(arr);
                void** sItems = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < sn; i++) {
                    if (!sItems[i] || !IsUnityObjectAlive(sItems[i])) continue;
                    if (s_offDisableSwitching) *(bool*)((char*)sItems[i] + s_offDisableSwitching) = false;
                    if (s_offBlockPayment)     *(bool*)((char*)sItems[i] + s_offBlockPayment) = false;
                }
            }
        }
    }

    // Player size scaling with zero-allocation dirty checking
    static float s_lastAppliedPlayerScale = 1.0f;
    static float s_lastFacingDirection = 1.0f;
    float targetScale = (g_config.playerSize > 0.1f) ? g_config.playerSize : 1.0f;

    // Fast path: if player size is 1.0f and scale was already restored to 1.0f, skip completely!
    if (targetScale == 1.0f && s_lastAppliedPlayerScale == 1.0f) {
        // Zero CPU overhead on default size
    } else if (fn_get_transform) {
        void* tr = fn_get_transform(self, mi_get_transform);
        if (tr) {
            static void* s_cTr = nullptr;
            static void* s_miSetScale = nullptr;
            static void* s_miGetScale = nullptr;
            static bool s_trMethodsInited = false;
            if (!s_trMethodsInited) {
                s_cTr = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
                if (s_cTr) {
                    s_miSetScale = FindMethod(s_cTr, "set_localScale", 1);
                    s_miGetScale = FindMethod(s_cTr, "get_localScale", 0);
                }
                s_trMethodsInited = true;
            }
            if (s_miSetScale && s_miGetScale) {
                typedef Vector3 (*t_get_Scale)(void*, const void*);
                typedef void (*t_set_Scale)(void*, Vector3, const void*);
                t_get_Scale fnGetScale = (t_get_Scale)MethodPtr(s_miGetScale);
                t_set_Scale fnSetScale = (t_set_Scale)MethodPtr(s_miSetScale);

                Vector3 curV = fnGetScale(tr, s_miGetScale);
                float facing = (curV.x < 0.0f) ? -1.0f : 1.0f;

                // Re-apply whenever config/facing changed OR the game reset transform.localScale back to 1.0f
                if (targetScale != s_lastAppliedPlayerScale ||
                    facing != s_lastFacingDirection ||
                    std::abs(curV.y - targetScale) > 0.005f ||
                    std::abs(std::abs(curV.x) - targetScale) > 0.005f) {
                    Vector3 newScale{ facing * targetScale, targetScale, targetScale };
                    fnSetScale(tr, newScale, s_miSetScale);
                    s_lastAppliedPlayerScale = targetScale;
                    s_lastFacingDirection = facing;
                }
            }
        }
    }

    // God Mode: make player damageable invulnerable
    static size_t s_offPlayerDmg = 0;
    static size_t s_offDmgInvuln = 0;
    static bool s_dmgInited = false;
    if (!s_dmgInited) {
        void* cP = FindClass("Assembly-CSharp", "", "Player");
        if (cP) s_offPlayerDmg = FieldOffset(cP, "<damageable>k__BackingField");
        if (!s_offPlayerDmg && cP) s_offPlayerDmg = FieldOffset(cP, "_damageable");
        void* cD = FindClass("Assembly-CSharp", "", "Damageable");
        if (cD) s_offDmgInvuln = FieldOffset(cD, "_isInvulnerable");
        s_dmgInited = true;
    }
    if (s_offPlayerDmg && s_offDmgInvuln) {
        void* pDmg = *(void**)((char*)self + s_offPlayerDmg);
        if (pDmg) {
            *(bool*)((char*)pDmg + s_offDmgInvuln) = g_config.godMode;
        }
    }

    // Infinite stamina override (does not tamper with wellFed duration so it won't linger 10 mins upon toggle off)
    static bool s_wasInfiniteStamina = false;
    bool steedAlive = (steed && IsUnityObjectAlive(steed));
    if (g_config.infiniteStamina && steedAlive) {
        if (off_steedStamina) *(float*)((char*)steed + off_steedStamina) = 100.0f;
        if (off_steedTired)   *(float*)((char*)steed + off_steedTired) = 0.0f;
        s_wasInfiniteStamina = true;
    } else if (s_wasInfiniteStamina && steedAlive) {
        // Toggled off: ensure any lingering artificial well-fed boost is cleared
        if (off_steedWellFed) *(float*)((char*)steed + off_steedWellFed) = 0.0f;
        s_wasInfiniteStamina = false;
    }

    // Mount ability no cooldown: zero _nextActivationTime on mounted steed's SteedAbility[]
    if (g_config.mountNoCooldown && steedAlive) {
        static size_t s_off_steedAbilities = 0;
        static size_t s_off_abNextTime = 0;
        static bool s_mountCdOffInited = false;
        if (!s_mountCdOffInited) {
            void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
            if (cSteed) s_off_steedAbilities = FieldOffset(cSteed, "steedAbilities");
            void* cSA = FindClass("Assembly-CSharp", "", "SteedAbility");
            if (cSA) s_off_abNextTime = FieldOffset(cSA, "_nextActivationTime");
            s_mountCdOffInited = true;
        }
        if (s_off_steedAbilities && s_off_abNextTime) {
            void* abArr = *(void**)((char*)steed + s_off_steedAbilities);
            if (abArr && il2cpp_array_length) {
                unsigned abLen = il2cpp_array_length(abArr);
                void** abItems = (void**)((char*)abArr + 0x20);
                for (unsigned k = 0; k < abLen && k < 16; k++) {
                    if (abItems[k] && IsUnityObjectAlive(abItems[k])) {
                        *(float*)((char*)abItems[k] + s_off_abNextTime) = 0.0f;
                    }
                }
            }
        }
    }

    // Sync WorkableTree.AutoChopTrees static toggle cleanly
    static int s_lastAutoChopSynced = -1;
    int desiredAutoChop = g_config.autoChopTrees ? 1 : 0;
    if (desiredAutoChop != s_lastAutoChopSynced) {
        s_lastAutoChopSynced = desiredAutoChop;
        SetAutoChopTrees(g_config.autoChopTrees);
    }

    // Global game speed (UnityEngine.Time.set_timeScale)
    static float s_lastAppliedGameSpeed = 1.0f;
    if (std::abs(g_config.gameSpeed - s_lastAppliedGameSpeed) > 0.01f) {
        static void* s_miSetTimeScale = nullptr;
        static bool s_timeScaleInited = false;
        if (!s_timeScaleInited) {
            void* cTime = FindClass("UnityEngine.CoreModule", "UnityEngine", "Time");
            if (cTime) s_miSetTimeScale = FindMethod(cTime, "set_timeScale", 1);
            s_timeScaleInited = true;
        }
        if (s_miSetTimeScale) {
            float speed = (g_config.gameSpeed >= 0.25f && g_config.gameSpeed <= 5.0f) ? g_config.gameSpeed : 1.0f;
            void* args[1] = { &speed };
            il2cpp_runtime_invoke(s_miSetTimeScale, nullptr, args, nullptr);
            s_lastAppliedGameSpeed = g_config.gameSpeed;
        }
    }

    // Big Bag logic (configurable capacity; restores vanilla when disabled)
    void* wallet = (off_wallet && self) ? *(void**)((char*)self + off_wallet) : nullptr;
    if (!wallet) wallet = GetPlayerWallet();
    if (wallet) {
        ApplyWalletState(wallet);

        int maxCap = g_config.bigBag ? GetBigBagCapacity() : 38;
        int curCoins = ReadWalletCoins(wallet);

        // Auto-bank purse overflow: only when bag is genuinely full and coins exceed capacity and Bank is unlocked!
        if (g_config.autoBankOverflow && curCoins > maxCap && IsBankUnlocked()) {
            int overflow = curCoins - maxCap;
            RemoveWalletCoins(wallet, overflow);
            extern void AddCoinsToBankVaultDirect(int amount);
            AddCoinsToBankVaultDirect(overflow);
        } else if (g_config.bigBag && curCoins > maxCap && nowTick - s_lastBagSpillTick >= 150) {
            s_lastBagSpillTick = nowTick;
            static void* s_mi_CoinFellFromBag = nullptr;
            static bool s_coinFellInited = false;
            if (!s_coinFellInited) {
                void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
                if (cPlayer) s_mi_CoinFellFromBag = FindMethod(cPlayer, "CoinFellFromBag", 1);
                s_coinFellInited = true;
            }
            if (s_mi_CoinFellFromBag) {
                typedef void (*t_CoinFell)(void*, int, const void*);
                ((t_CoinFell)MethodPtr(s_mi_CoinFellFromBag))(self, 0 /*CurrencyType.Coins*/, s_mi_CoinFellFromBag);
            } else {
                RemoveWalletCoins(wallet, 1);
                DoDropCoins(1);
            }
        }
    }

    // Hotkey checks if enabled
    if (g_config.enableHotkeys) {
        static bool cWasDown = false, gWasDown = false, fWasDown = false, tWasDown = false, acWasDown = false;
        bool cDown   = g_config.dropCoinsKey      ? ((GetAsyncKeyState(g_config.dropCoinsKey) & 0x8000) != 0) : false;
        bool gDown   = g_config.dropGemsKey       ? ((GetAsyncKeyState(g_config.dropGemsKey) & 0x8000) != 0) : false;
        bool fDown   = (GetAsyncKeyState('F') & 0x8000) != 0;
        bool tDown   = g_config.cutTreesKey       ? ((GetAsyncKeyState(g_config.cutTreesKey) & 0x8000) != 0) : false;
        bool acDown  = g_config.autoChopKey       ? ((GetAsyncKeyState(g_config.autoChopKey) & 0x8000) != 0) : false;

        if (cDown && !cWasDown) DropCoins(g_config.dropCoinCount > 0 ? g_config.dropCoinCount : 10);
        if (gDown && !gWasDown) DropGems(g_config.dropGemCount > 0 ? g_config.dropGemCount : 2);
        // Note: VK_SPACE is handled in overlay.cpp WndProc on keydown to prevent duplicate launches
        if (fDown && !fWasDown && !g_menuVisible) {
            TriggerSpecialWeapon();
        }
        if (tDown && !tWasDown && !g_menuVisible) {
            CutSelectedTrees();
        }
        if (acDown && !acWasDown && !g_menuVisible) {
            g_config.autoChopTrees = !g_config.autoChopTrees;
            SetAutoChopTrees(g_config.autoChopTrees);
            SaveConfig();
            LogAction("AutoChop", LogType::Action, TR_RAW("TOAST_TOGGLE_FMT"),
                      TR_RAW("CHK_AUTO_CHOP_TREES"),
                      TR_RAW(g_config.autoChopTrees ? "STATE_ON" : "STATE_OFF"));
        }

        // Remote Shop Instant Buy hotkeys (1-7)
        static bool buyWasDown[7] = { false, false, false, false, false, false, false };
        const int buyKeys[7] = {
            g_config.buyArcherKey, g_config.buyWorkerKey, g_config.buyFarmerKey,
            g_config.buyPikeKey,   g_config.buyBarrelKey, g_config.buyKnightKey,
            g_config.buySwordKey
        };
        for (int b = 0; b < 7; ++b) {
            bool bDown = buyKeys[b] ? ((GetAsyncKeyState(buyKeys[b]) & 0x8000) != 0) : false;
            if (bDown && !buyWasDown[b] && !g_menuVisible) {
                RemoteBuyShopUnit(b);
            }
            buyWasDown[b] = bDown;
        }

#if KE_ENABLE_MUSIC_HUB
        static bool mppWasDown = false, mnxWasDown = false;
        bool mppDown = g_config.musicPlayPauseKey ? ((GetAsyncKeyState(g_config.musicPlayPauseKey) & 0x8000) != 0) : false;
        bool mnxDown = g_config.musicNextKey      ? ((GetAsyncKeyState(g_config.musicNextKey) & 0x8000) != 0) : false;
        if (mppDown && !mppWasDown && (!g_menuVisible || g_config.musicPlayPauseKey == VK_MEDIA_PLAY_PAUSE)) {
            MusicTogglePause();
        }
        if (mnxDown && !mnxWasDown && (!g_menuVisible || g_config.musicNextKey == VK_MEDIA_NEXT_TRACK)) {
            MusicNext();
        }
        mppWasDown = mppDown;
        mnxWasDown = mnxDown;
#endif

        cWasDown   = cDown;
        gWasDown   = gDown;
        fWasDown   = fDown;
        tWasDown   = tDown;
        acWasDown  = acDown;
    }
}

typedef void (*t_ArtemisTriggerAbility)(void* self, const void* mi);
static t_ArtemisTriggerAbility o_ArtemisTriggerAbility = nullptr;
static void hk_ArtemisTriggerAbility(void* self, const void* mi) {
    ApplyArtemisSettings(self);
    if (o_ArtemisTriggerAbility) o_ArtemisTriggerAbility(self, mi);
}

typedef void (*t_ThorTriggerAbility)(void* self, const void* mi);
static t_ThorTriggerAbility o_ThorTriggerAbility = nullptr;
static void hk_ThorTriggerAbility(void* self, const void* mi) {
    ApplyThorSettings(self);
    if (o_ThorTriggerAbility) o_ThorTriggerAbility(self, mi);
}

void ApplyRaSettings(void* raComp);
typedef void (*t_RaTriggerAbility)(void* self, const void* mi);
static t_RaTriggerAbility o_RaTriggerAbility = nullptr;
static void hk_RaTriggerAbility(void* self, const void* mi) {
    ApplyRaSettings(self);
    if (o_RaTriggerAbility) o_RaTriggerAbility(self, mi);
}

// Forward declarations for Worker siege safety
static size_t off_workerWorkTime = 0;
static size_t off_workerCurrentWork = 0;
static float s_baseWorkTime = 0.0f;

typedef void (*t_WorkerSetCurrentWork)(void* self, void* work, const void* mi);
static t_WorkerSetCurrentWork o_WorkerSetCurrentWork = nullptr;

static void hk_WorkerSetCurrentWork(void* self, void* work, const void* mi) {
    if (o_WorkerSetCurrentWork) o_WorkerSetCurrentWork(self, work, mi);
    if (!self) return;
    // Only clamp workTime on siege stations if builder efficiency/hyper-builders is actually active!
    if (!g_config.hyperBuilders && std::abs(g_config.builderEfficiency - 1.0f) < 0.01f) return;
    if (IsUnityObjectAlive(work)) {
        static void* s_cBallista = nullptr;
        static void* s_cCatapult = nullptr;
        static void* s_cFireTower = nullptr;
        static void* s_cOil = nullptr;
        static bool  s_siegeClsInited = false;
        if (!s_siegeClsInited) {
            s_cBallista  = FindClass("Assembly-CSharp", "", "Ballista");
            s_cCatapult  = FindClass("Assembly-CSharp", "", "Catapult");
            s_cFireTower = FindClass("Assembly-CSharp", "", "FireTower");
            s_cOil       = FindClass("Assembly-CSharp", "", "OilBarrel");
            s_siegeClsInited = true;
        }
        void* klass = *(void**)work;
        if (klass && (klass == s_cBallista || klass == s_cCatapult || klass == s_cFireTower || klass == s_cOil)) {
            if (off_workerWorkTime) {
                *(float*)((char*)self + off_workerWorkTime) = (s_baseWorkTime >= 0.5f) ? s_baseWorkTime : 1.0f;
            }
        }
    }
}

struct PendingBuildingUndo {
    int     prefabId = -1;
    Vector3 pos{};
    void*   parent = nullptr;
    int     paidCoins = 0;
};
static std::vector<PendingBuildingUndo> s_pendingBuildingUndos;

static void RecordPayableUpgradeUndo(void* self) {
    if (g_isExiting || !g_isGamePlaying || !IsUnityObjectAlive(self) ||
        !fn_get_gameObject || !fn_GetComponent || !fn_get_transform || !fn_get_position) return;

    static void*  s_typePrefabID = nullptr;
    static size_t s_offPrefabId = 0;
    static size_t s_offPayPrice = 0;
    static size_t s_offPayCurrency = 0;
    static void*  s_miGetParent = nullptr;
    static bool   s_puUndoInited = false;
    if (!s_puUndoInited) {
        void* cPID = FindClass("Assembly-CSharp", "", "PrefabID");
        if (cPID) {
            s_typePrefabID = il2cpp_type_get_object(il2cpp_class_get_type(cPID));
            s_offPrefabId = FieldOffset(cPID, "prefabID");
        }
        void* cPay = FindClass("Assembly-CSharp", "", "Payable");
        if (cPay) {
            s_offPayPrice = FieldOffset(cPay, "price");
            s_offPayCurrency = FieldOffset(cPay, "currencyType");
        }
        void* cTr = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
        if (cTr) s_miGetParent = FindMethod(cTr, "get_parent", 0);
        s_puUndoInited = true;
    }

    if (!s_typePrefabID || !s_offPrefabId) return;

    // Walk up Transform parents (up to 4 levels) to locate PrefabID in case PayableUpgrade is on a child GO
    void* tr = fn_get_transform(self, mi_get_transform);
    void* curTr = tr;
    void* pidComp = nullptr;
    void* targetTr = tr;
    typedef void* (*t_getParent)(void*, const void*);
    auto fnGetParent = s_miGetParent ? (t_getParent)MethodPtr(s_miGetParent) : nullptr;
    for (int depth = 0; depth < 4 && curTr && IsUnityObjectAlive(curTr); depth++) {
        void* go = fn_get_gameObject(curTr, mi_get_gameObject);
        void* comp = go ? fn_GetComponent(go, s_typePrefabID, mi_GetComponent) : nullptr;
        if (comp && IsUnityObjectAlive(comp)) {
            pidComp = comp;
            targetTr = curTr;
            break;
        }
        curTr = fnGetParent ? fnGetParent(curTr, s_miGetParent) : nullptr;
    }

    if (!pidComp || !targetTr) return;

    int pid = *(int*)((char*)pidComp + s_offPrefabId);
    // Exclude Castle0..Castle7 (0..6, 48) so the player can never accidentally soft-lock Town Center
    bool isCastle = (pid >= 0 && pid <= 6) || (pid == 48);
    int cType = s_offPayCurrency ? *(int*)((char*)self + s_offPayCurrency) : 0; // 0 = Coins
    if (pid >= 0 && !isCastle && cType == 0) {
        int paid = g_config.oneCoinEverything ? 1 : (s_offPayPrice ? *(int*)((char*)self + s_offPayPrice) : 0);
        if (paid < 0) paid = 0;
        PendingBuildingUndo entry{};
        entry.prefabId = pid;
        entry.pos = fn_get_position(targetTr, mi_get_position);
        entry.paidCoins = paid;
        entry.parent = fnGetParent ? fnGetParent(targetTr, s_miGetParent) : nullptr;

        // Replace any older entry at the same X position
        s_pendingBuildingUndos.erase(
            std::remove_if(s_pendingBuildingUndos.begin(), s_pendingBuildingUndos.end(),
                [&](const PendingBuildingUndo& e) { return std::abs(e.pos.x - entry.pos.x) < 2.5f; }),
            s_pendingBuildingUndos.end());
        if (s_pendingBuildingUndos.size() >= 64) {
            s_pendingBuildingUndos.erase(s_pendingBuildingUndos.begin());
        }
        s_pendingBuildingUndos.push_back(entry);
        LogVerbose("CancelBuild", "Recorded building undo: prefabID=%d x=%.1f paid=%d", pid, entry.pos.x, paid);
    }
}

typedef void (*t_PayableUpgradePay)(void* self, const void* mi);
static t_PayableUpgradePay o_PayableUpgradePay = nullptr;
static t_PayableUpgradePay o_PayableUpgradeNow = nullptr;

static void hk_PayableUpgradePay(void* self, const void* mi) {
    RecordPayableUpgradeUndo(self);
    if (o_PayableUpgradePay) o_PayableUpgradePay(self, mi);
}

static void hk_PayableUpgradeNow(void* self, const void* mi) {
    RecordPayableUpgradeUndo(self);
    if (o_PayableUpgradeNow) o_PayableUpgradeNow(self, mi);
}

typedef bool (*t_PayableTreeCan)(void* self, void* player, const void* mi);
static t_PayableTreeCan o_PayableTreeCanSelect = nullptr;
static t_PayableTreeCan o_PayableTreeCanPay = nullptr;

static bool IsInteriorTreeMarkable(void* payableTree) {
    static size_t s_offPTWorkable = 0;
    static size_t s_offWTMarked = 0;
    static size_t s_offWTChopped = 0;
    static bool s_ptInited = false;
    if (!s_ptInited) {
        void* cPT = FindClass("Assembly-CSharp", "", "PayableTree");
        if (cPT) s_offPTWorkable = FieldOffset(cPT, "_workable");
        void* cWT = FindClass("Assembly-CSharp", "", "WorkableTree");
        if (cWT) {
            s_offWTMarked = FieldOffset(cWT, "_marked");
            s_offWTChopped = FieldOffset(cWT, "_chopped");
        }
        s_ptInited = true;
    }
    if (!s_offPTWorkable) return false;
    void* wt = *(void**)((char*)payableTree + s_offPTWorkable);
    if (!IsUnityObjectAlive(wt)) return false;
    if (s_offWTMarked && *(bool*)((char*)wt + s_offWTMarked)) return false;
    if (s_offWTChopped && *(bool*)((char*)wt + s_offWTChopped)) return false;
    return true;
}

static bool hk_PayableTreeCanSelect(void* self, void* player, const void* mi) {
    if (!g_isExiting && g_isGamePlaying && g_config.markAnyTree && IsUnityObjectAlive(self) && IsInteriorTreeMarkable(self)) {
        return true;
    }
    return o_PayableTreeCanSelect ? o_PayableTreeCanSelect(self, player, mi) : false;
}

static bool hk_PayableTreeCanPay(void* self, void* player, const void* mi) {
    if (!g_isExiting && g_isGamePlaying && g_config.markAnyTree && IsUnityObjectAlive(self) && IsInteriorTreeMarkable(self)) {
        return true;
    }
    return o_PayableTreeCanPay ? o_PayableTreeCanPay(self, player, mi) : false;
}

typedef void (*t_ForestItemFadeAndRemove)(void* self, float delay, const void* mi);
static t_ForestItemFadeAndRemove o_ForestItemFadeAndRemove = nullptr;

static void hk_ForestItemFadeAndRemove(void* self, float delay, const void* mi) {
    if (!g_isExiting && g_isGamePlaying && (g_config.protectCampsWhenClearing || g_config.protectMerchantCamp) &&
        IsUnityObjectAlive(self) && fn_get_gameObject && fn_GetComponent) {
        static void* s_typeBeggarCampFI = nullptr;
        static void* s_typeMerchantFI   = nullptr;
        static bool  s_fiTypesInited    = false;
        if (!s_fiTypesInited) {
            void* cBC = FindClass("Assembly-CSharp", "", "BeggarCamp");
            if (cBC) s_typeBeggarCampFI = il2cpp_type_get_object(il2cpp_class_get_type(cBC));
            void* cMS = FindClass("Assembly-CSharp", "", "MerchantSpawner");
            if (cMS) s_typeMerchantFI = il2cpp_type_get_object(il2cpp_class_get_type(cMS));
            s_fiTypesInited = true;
        }
        void* go = fn_get_gameObject(self, mi_get_gameObject);
        if (IsUnityObjectAlive(go)) {
            if (g_config.protectCampsWhenClearing && s_typeBeggarCampFI &&
                fn_GetComponent(go, s_typeBeggarCampFI, mi_GetComponent)) {
                return; // Keep Vagrant Camp intact even if surrounding trees are cleared (also guards Pharaoh Lands vanilla bug)
            }
            if (g_config.protectMerchantCamp && s_typeMerchantFI &&
                fn_GetComponent(go, s_typeMerchantFI, mi_GetComponent)) {
                return; // Keep Merchant Camp intact even if surrounding trees are cleared
            }
        }
    }
    if (o_ForestItemFadeAndRemove) o_ForestItemFadeAndRemove(self, delay, mi);
}

typedef void (*t_DroppableDropInWater)(void* self, const void* mi);
static t_DroppableDropInWater o_DroppableDropInWater = nullptr;

static void hk_DroppableDropInWater(void* self, const void* mi) {
    if (g_config.coinsStayDry && g_isGamePlaying && IsUnityObjectAlive(self)) {
        static void* s_cDropCurr = nullptr;
        static void* s_miSetPolicy = nullptr;
        static void* s_miSetFake = nullptr;
        static bool  s_dropInited = false;
        if (!s_dropInited) {
            s_cDropCurr = FindClass("Assembly-CSharp", "", "DroppableCurrency");
            void* cDrop = FindClass("Assembly-CSharp", "", "Droppable");
            if (cDrop) {
                s_miSetPolicy = FindMethod(cDrop, "set_pickUpPolicy", 1);
                s_miSetFake   = FindMethod(cDrop, "SetFake", 1);
            }
            s_dropInited = true;
        }
        // Only intercept DroppableCurrency (coins/gems), never the Crown!
        if (!s_cDropCurr || *(void**)self == s_cDropCurr) {
            // Game sets pickUpPolicy = PickUpPolicy.Blocked (5) right before calling DropInWater();
            // restore it to PickUpPolicy.Anybody (0) and un-fake so the player can pick the coin/gem back up!
            if (s_miSetPolicy) {
                typedef void (*t_SetPolicy)(void*, int, const void*);
                void* fn = MethodPtr(s_miSetPolicy);
                if (fn) ((t_SetPolicy)fn)(self, 0 /*PickUpPolicy.Anybody*/, s_miSetPolicy);
            }
            if (s_miSetFake) {
                typedef void (*t_SetFake)(void*, bool, const void*);
                void* fn = MethodPtr(s_miSetFake);
                if (fn) ((t_SetFake)fn)(self, false, s_miSetFake);
            }
            return; // Buoyant Currency: keep coins/gems dry and pickable across all campaigns/DLCs
        }
    }
    if (o_DroppableDropInWater) o_DroppableDropInWater(self, mi);
}

typedef void* (*t_GetSteedByType)(void* self, int steedType, const void* mi);
static t_GetSteedByType o_GetSteedByType = nullptr;

static void* hk_GetSteedByType(void* self, int steedType, const void* mi) {
    void* res = o_GetSteedByType ? o_GetSteedByType(self, steedType, mi) : nullptr;
    // SteedType: Bear=0, P1Default=8, P2Default=9 (INVALID is -1)
    if (!self || !o_GetSteedByType || steedType < 0 || steedType == 8 || steedType == 9) return res;

    // Only trigger cross-DLC fallback when GetSteedByType actually missed and fell back to P1Default (8).
    void* defaultSteed = o_GetSteedByType(self, 8 /*SteedType.P1Default*/, mi);
    if (res && res != defaultSteed) return res;

    // Cross-DLC mount fallback: load the official prefab via SteedX.GetPrefabPath(steedType) + Resources.Load
    // so we never accidentally clone a loading-screen or pooled scene Steed instance.
    static void* s_typeSteed = nullptr;
    static void* s_miGetPrefabPath = nullptr;
    static void* s_miResLoad = nullptr;
    static bool s_resInited = false;
    if (!s_resInited) {
        void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
        if (cSteed) s_typeSteed = il2cpp_type_get_object(il2cpp_class_get_type(cSteed));
        void* cSteedX = FindClass("Assembly-CSharp", "", "SteedX");
        if (cSteedX) s_miGetPrefabPath = FindMethod(cSteedX, "GetPrefabPath", 1);
        void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
        if (cRes) s_miResLoad = FindMethod(cRes, "Load", 1);
        s_resInited = true;
    }
    if (s_typeSteed && s_miGetPrefabPath && MethodPtr(s_miGetPrefabPath) && s_miResLoad && fn_GetComponent && mi_GetComponent) {
        typedef void* (*t_GetPrefabPath)(int, const void*);
        void* ilPath = ((t_GetPrefabPath)MethodPtr(s_miGetPrefabPath))(steedType, s_miGetPrefabPath);
        if (ilPath) {
            void* loadArgs[1] = { ilPath };
            void* exc = nullptr;
            void* prefabGO = il2cpp_runtime_invoke(s_miResLoad, nullptr, loadArgs, &exc);
            if (!exc && prefabGO && IsUnityObjectAlive(prefabGO)) {
                void* steedComp = fn_GetComponent(prefabGO, s_typeSteed, mi_GetComponent);
                if (steedComp && IsUnityObjectAlive(steedComp)) {
                    LogVerbose("MOUNT", "GetSteedByType(%d) loaded cross-DLC steed prefab via Resources.Load -> %p", steedType, steedComp);
                    return steedComp;
                }
            }
        }
    }
    return res;
}

static void UpdateLargerBeggarCamps() {
    static int s_lastTargetMax = 2;
    static void* s_lastCampKingdom = nullptr;
    void* curK = GetKingdomSingleton();
    if (!curK) return;
    int targetMax = (g_config.campMaxVagrants > 2) ? g_config.campMaxVagrants : (g_config.largerCamps ? 6 : 2);
    if (targetMax < 2) targetMax = 2;
    if (targetMax > 20) targetMax = 20;
    bool changed = (targetMax != s_lastTargetMax) || (curK != s_lastCampKingdom);
    if (!changed) return;
    if (targetMax <= 2 && s_lastTargetMax <= 2) {
        s_lastCampKingdom = curK;
        return;
    }
    s_lastTargetMax = targetMax;
    s_lastCampKingdom = curK;

    static void* s_tCamp = nullptr;
    static size_t s_offMaxBeggars = 0;
    static bool s_campInited = false;
    if (!s_campInited) {
        void* cCamp = FindClass("Assembly-CSharp", "", "BeggarCamp");
        if (cCamp) {
            s_tCamp = il2cpp_type_get_object(il2cpp_class_get_type(cCamp));
            s_offMaxBeggars = FieldOffset(cCamp, "maxBeggars");
        }
        s_campInited = true;
    }
    if (!s_tCamp || !s_offMaxBeggars || !fn_FindAll) return;
    void* arr = fn_FindAll(s_tCamp, mi_FindAll);
    if (!arr) return;
    unsigned n = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    for (unsigned i = 0; i < n; ++i) {
        if (items[i] && IsUnityObjectAlive(items[i])) {
            *(int*)((char*)items[i] + s_offMaxBeggars) = targetMax;
        }
    }
}

typedef bool (*t_SteedAbilityIsReady)(void* self, const void* mi);
static t_SteedAbilityIsReady o_SteedAbilityIsReady = nullptr;
static size_t s_off_saNextActivation = 0;

static bool hk_SteedAbilityIsReady(void* self, const void* mi) {
    if (g_config.mountNoCooldown && self && s_off_saNextActivation) {
        *(float*)((char*)self + s_off_saNextActivation) = 0.0f;
    }
    return o_SteedAbilityIsReady ? o_SteedAbilityIsReady(self, mi) : false;
}

typedef int  (*t_PayableGetPlayerPrice)(void* self, void* player, const void* mi);
typedef void (*t_PayableSelect)(void* self, void* player, const void* mi);
static t_PayableGetPlayerPrice o_PayableGetPlayerPrice = nullptr;
static t_PayableSelect         o_PayableSelect         = nullptr;
static void*  s_cPayable            = nullptr;
static size_t s_off_payablePrice    = 0;
static size_t s_off_payableCurrency = 0;

static inline bool IsPayableInstance(void* self) {
    if (!self || !s_cPayable || !il2cpp_class_get_parent) return false;
    void* klass = *(void**)self;
    for (int depth = 0; klass && depth < 16; depth++) {
        if (klass == s_cPayable) return true;
        klass = il2cpp_class_get_parent(klass);
    }
    return false;
}

static inline bool IsOneCoinEligiblePayable(void* self) {
    if (!g_config.oneCoinEverything || !g_isGamePlaying || !self || !s_off_payableCurrency) return false;
    if (!IsPayableInstance(self)) return false;
    int currency = *(int*)((char*)self + s_off_payableCurrency);
    return currency == 0; // CurrencyType.Coins == 0
}

static int hk_PayableGetPlayerPrice(void* self, void* player, const void* mi) {
    if (IsOneCoinEligiblePayable(self)) return 1;
    return o_PayableGetPlayerPrice ? o_PayableGetPlayerPrice(self, player, mi) : 1;
}

typedef Vector3 (*t_PayableFloatingCoinPos)(void* self, int coinIndex, const void* mi);
static t_PayableFloatingCoinPos o_PayableFloatingCoinPos = nullptr;

static Vector3 hk_PayableFloatingCoinPos(void* self, int coinIndex, const void* mi) {
    if (!o_PayableFloatingCoinPos) return { 0.0f, 0.0f, 0.0f };
    if (IsOneCoinEligiblePayable(self) && s_off_payablePrice) {
        int* pPrice = (int*)((char*)self + s_off_payablePrice);
        int saved = *pPrice;
        if (saved > 1) {
            *pPrice = 1;
            Vector3 res = o_PayableFloatingCoinPos(self, coinIndex, mi);
            *pPrice = saved;
            return res;
        }
    }
    return o_PayableFloatingCoinPos(self, coinIndex, mi);
}

static void hk_PayableSelect(void* self, void* player, const void* mi) {
    if (!o_PayableSelect) return;
    if (IsOneCoinEligiblePayable(self) && s_off_payablePrice) {
        int* pPrice = (int*)((char*)self + s_off_payablePrice);
        int saved = *pPrice;
        if (saved > 1) {
            *pPrice = 1;
            o_PayableSelect(self, player, mi);
            *pPrice = saved;
            return;
        }
    }
    o_PayableSelect(self, player, mi);
}

void InitFeatures() {
    Log("InitFeatures: resolving game classes & methods...");
    BeginHookBatch();

    void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
    if (cPlayer) {
        off_wallet      = FieldOffset(cPlayer, "<wallet>k__BackingField");
        if (!off_wallet) off_wallet = FieldOffset(cPlayer, "wallet");
        if (!off_wallet) off_wallet = FieldOffset(cPlayer, "_wallet");

        off_playerMover = FieldOffset(cPlayer, "<mover>k__BackingField");
        if (!off_playerMover) off_playerMover = FieldOffset(cPlayer, "mover");
        if (!off_playerMover) off_playerMover = FieldOffset(cPlayer, "_mover");

        off_playerSteed = FieldOffset(cPlayer, "_steed");
        if (!off_playerSteed) off_playerSteed = FieldOffset(cPlayer, "<steed>k__BackingField");
        if (!off_playerSteed) off_playerSteed = FieldOffset(cPlayer, "steed");

        off_prevDir = FieldOffset(cPlayer, "_previousActiveDirection");
        if (!off_prevDir) off_prevDir = FieldOffset(cPlayer, "_previousKeyDirection");

        HookMethod(cPlayer, "Update", 0, (void*)hk_PlayerUpdate, (void**)&o_PlayerUpdate);
        HookMethod(cPlayer, "OnReceiveDamageHandler", 3, (void*)hk_PlayerOnReceiveDamage, (void**)&o_PlayerOnReceiveDamage);
        HookMethod(cPlayer, "LoseCrown", 3, (void*)hk_LoseCrown, (void**)&o_LoseCrown);
    }

    void* cWallet = FindClass("Assembly-CSharp", "", "Wallet");
    if (cWallet) {
        off_capacity = FieldOffset(cWallet, "TotalCapacity");
        if (!off_capacity) off_capacity = FieldOffset(cWallet, "<TotalCapacity>k__BackingField");
        if (!off_capacity) off_capacity = FieldOffset(cWallet, "_totalCapacity");
        Log("InitFeatures: Wallet.TotalCapacity offset = 0x%zx", off_capacity);

        HookMethod(cWallet, "Awake", 0, (void*)hk_WalletAwake, (void**)&o_WalletAwake);
        HookMethod(cWallet, "Start", 0, (void*)hk_WalletStart, (void**)&o_WalletStart);
    }

    // CurrencyBag & BagCurrency hooks: scale down physical coins and prevent spillover drops
    void* cBag = FindClass("Assembly-CSharp", "", "CurrencyBag");
    if (cBag) {
        HookMethod(cBag, "CurrencyFell", 1, (void*)hk_CurrencyFell, (void**)&o_CurrencyFell);
        Log("InitFeatures: CurrencyBag.CurrencyFell hooked");
    }
    void* cBagCurr = FindClass("Assembly-CSharp", "", "BagCurrency");
    if (cBagCurr) {
        HookMethod(cBagCurr, "ResetVisuals", 3, (void*)hk_BagCurrResetVisuals, (void**)&o_BagCurrResetVisuals);
        Log("InitFeatures: BagCurrency.ResetVisuals hooked");
    }
    void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
    if (cSteed) {
        off_steedStamina = FieldOffset(cSteed, "<Stamina>k__BackingField");
        if (!off_steedStamina) off_steedStamina = FieldOffset(cSteed, "stamina");
        if (!off_steedStamina) off_steedStamina = FieldOffset(cSteed, "_stamina");

        off_steedTired   = FieldOffset(cSteed, "_tiredTimer");
        if (!off_steedTired) off_steedTired = FieldOffset(cSteed, "tiredTime");

        off_steedWellFed = FieldOffset(cSteed, "<WellFedTimer>k__BackingField");
        if (!off_steedWellFed) off_steedWellFed = FieldOffset(cSteed, "wellFedTime");

        off_steedMover = FieldOffset(cSteed, "_mover");
        if (!off_steedMover) off_steedMover = FieldOffset(cSteed, "<mover>k__BackingField");
        if (!off_steedMover) off_steedMover = FieldOffset(cSteed, "mover");
    }

    void* cMover = FindClass("Assembly-CSharp", "", "Mover");
    if (cMover) {
        HookMethod(cMover, "SetSpeed", 1, (void*)hk_SetSpeed1, (void**)&o_SetSpeed1);
        HookMethod(cMover, "SetSpeed", 2, (void*)hk_SetSpeed2, (void**)&o_SetSpeed2);
        HookMethod(cMover, "ForceSetSpeed", 2, (void*)hk_ForceSetSpeed, (void**)&o_ForceSetSpeed);
        HookMethod(cMover, "SetDirection", 1, (void*)hk_SetDirection, (void**)&o_SetDirection);
        mi_GetDirection = FindMethod(cMover, "GetDirection", 0);
        if (mi_GetDirection) fn_GetDirection = (t_GetDirection)MethodPtr(mi_GetDirection);
    }

    // Lifecycle hooks for safe, instant save-and-exit
    void* cMenu = FindClass("Assembly-CSharp", "", "Menu");
    if (cMenu) {
        HookMethod(cMenu, "OnButtonSaveAndQuit", 0, (void*)hk_OnButtonSaveAndQuit, (void**)&o_OnButtonSaveAndQuit);
    }

    void* cAppMgr = FindClass("Assembly-CSharp", "", "ApplicationManager");
    if (cAppMgr) {
        HookMethod(cAppMgr, "OnApplicationQuit", 0, (void*)hk_OnApplicationQuit, (void**)&o_OnApplicationQuit);
    }

    void* cPool = FindClass("Assembly-CSharp", "", "Pool");
    if (cPool) {
        mi_SpawnGO = FindMethod(cPool, "SpawnGO", 7);
        fn_SpawnGO = (t_SpawnGO)MethodPtr(mi_SpawnGO);
    }

    void* cCurExt = FindClass("Assembly-CSharp", "", "CurrencyManagerExt");
    if (cCurExt) {
        mi_SpawnCurrency = FindMethod(cCurExt, "SpawnCurrency", 4);
        fn_SpawnCurrency = (t_SpawnCurrency)MethodPtr(mi_SpawnCurrency);
    }

    void* cDroppable = FindClass("Assembly-CSharp", "", "Droppable");
    if (cDroppable) {
        mi_Drop = FindMethod(cDroppable, "Drop", 7);
        fn_Drop = (t_Drop)MethodPtr(mi_Drop);
    }

    void* cArtemis = FindClass("Assembly-CSharp", "", "ArtemisBow");
    if (cArtemis) {
        HookMethod(cArtemis, "TriggerItemAbility", 0, (void*)hk_ArtemisTriggerAbility, (void**)&o_ArtemisTriggerAbility);
    }

    void* cThor = FindClass("Assembly-CSharp", "", "ThorItem");
    if (cThor) {
        HookMethod(cThor, "TriggerItemAbility", 0, (void*)hk_ThorTriggerAbility, (void**)&o_ThorTriggerAbility);
        Log("InitFeatures: ThorItem.TriggerItemAbility hooked");
    }

    void* cRa = FindClass("Assembly-CSharp", "", "StaffOfRa");
    if (cRa) {
        HookMethod(cRa, "TriggerItemAbility", 0, (void*)hk_RaTriggerAbility, (void**)&o_RaTriggerAbility);
        Log("InitFeatures: StaffOfRa.TriggerItemAbility hooked");
    }

    void* cWorkerHook = FindClass("Assembly-CSharp", "", "Worker");
    if (cWorkerHook) {
        off_workerWorkTime = FieldOffset(cWorkerHook, "workTime");
        off_workerCurrentWork = FieldOffset(cWorkerHook, "_currentWork");
        if (!off_workerCurrentWork) off_workerCurrentWork = FieldOffset(cWorkerHook, "currentWork");
        HookMethod(cWorkerHook, "SetCurrentWork", 1, (void*)hk_WorkerSetCurrentWork, (void**)&o_WorkerSetCurrentWork);
        Log("InitFeatures: Worker.SetCurrentWork hooked");
    }

    void* cSteedAb = FindClass("Assembly-CSharp", "", "SteedAbility");
    if (cSteedAb) {
        s_off_saNextActivation = FieldOffset(cSteedAb, "_nextActivationTime");
        HookMethod(cSteedAb, "get_IsAbilityReady", 0, (void*)hk_SteedAbilityIsReady, (void**)&o_SteedAbilityIsReady);
        Log("InitFeatures: SteedAbility.get_IsAbilityReady hooked");
    }

    void* cPayableHook = FindClass("Assembly-CSharp", "", "Payable");
    if (cPayableHook) {
        s_cPayable            = cPayableHook;
        s_off_payablePrice    = FieldOffset(cPayableHook, "price");
        s_off_payableCurrency = FieldOffset(cPayableHook, "_currency");
        // NOTE: Do NOT hook Payable.get_Price (4-byte getter folded by MSVC /OPT:ICF onto unrelated UI/Menu getters!)
        HookMethod(cPayableHook, "GetPlayerPrice", 1, (void*)hk_PayableGetPlayerPrice, (void**)&o_PayableGetPlayerPrice);
        HookMethod(cPayableHook, "Select",         1, (void*)hk_PayableSelect,         (void**)&o_PayableSelect);
        HookMethod(cPayableHook, "FloatingCoinPosition", 1, (void*)hk_PayableFloatingCoinPos, (void**)&o_PayableFloatingCoinPos);
        Log("InitFeatures: Payable 1-Coin hooks installed (priceOff=0x%zx curOff=0x%zx)",
            s_off_payablePrice, s_off_payableCurrency);
    }

    void* cDroppableHook = FindClass("Assembly-CSharp", "", "Droppable");
    if (cDroppableHook) {
        HookMethod(cDroppableHook, "DropInWater", 0, (void*)hk_DroppableDropInWater, (void**)&o_DroppableDropInWater);
        Log("InitFeatures: Droppable.DropInWater hooked (Buoyant Currency)");
    }

    void* cForestItemHook = FindClass("Assembly-CSharp", "", "ForestItem");
    if (cForestItemHook) {
        HookMethod(cForestItemHook, "FadeAndRemove", 1, (void*)hk_ForestItemFadeAndRemove, (void**)&o_ForestItemFadeAndRemove);
        Log("InitFeatures: ForestItem.FadeAndRemove hooked (Protect Camps)");
    }

    void* cPayableTreeHook = FindClass("Assembly-CSharp", "", "PayableTree");
    if (cPayableTreeHook) {
        HookMethod(cPayableTreeHook, "CanSelect", 1, (void*)hk_PayableTreeCanSelect, (void**)&o_PayableTreeCanSelect);
        HookMethod(cPayableTreeHook, "CanPay", 1, (void*)hk_PayableTreeCanPay, (void**)&o_PayableTreeCanPay);
        Log("InitFeatures: PayableTree.CanSelect/CanPay hooked (Mark Any Tree)");
    }

    void* cPayableUpgradeHook = FindClass("Assembly-CSharp", "", "PayableUpgrade");
    if (cPayableUpgradeHook) {
        HookMethod(cPayableUpgradeHook, "Pay", 0, (void*)hk_PayableUpgradePay, (void**)&o_PayableUpgradePay);
        HookMethod(cPayableUpgradeHook, "UpgradeNow", 0, (void*)hk_PayableUpgradeNow, (void**)&o_PayableUpgradeNow);
        Log("InitFeatures: PayableUpgrade.Pay/UpgradeNow hooked (Cancel Construction & Refund)");
    }

    void* cBiomeAssets = FindClass("Assembly-CSharp", "", "BiomeSpecificAssets");
    if (cBiomeAssets) {
        HookMethod(cBiomeAssets, "GetSteedByType", 1, (void*)hk_GetSteedByType, (void**)&o_GetSteedByType);
        Log("InitFeatures: BiomeSpecificAssets.GetSteedByType hooked (cross-DLC mount persistence)");
    }

    Log("InitFeatures: SpawnCur=%p Drop=%p SpawnGO=%p walletOff=0x%zx moverOff=0x%zx steedOff=0x%zx",
        fn_SpawnCurrency, fn_Drop, fn_SpawnGO, off_wallet, off_playerMover, off_playerSteed);

    // Boulder & Physics
    void* cBD = FindClass("Assembly-CSharp", "", "BoulderData");
    if (cBD) {
        g_typeBoulderData = il2cpp_type_get_object(il2cpp_class_get_type(cBD));
        off_bdBoulder = FieldOffset(cBD, "_boulder");
        if (!off_bdBoulder) off_bdBoulder = FieldOffset(cBD, "boulder");
    }
    void* cCatapult = FindClass("Assembly-CSharp", "", "Catapult");
    if (cCatapult) {
        g_typeCatapult = il2cpp_type_get_object(il2cpp_class_get_type(cCatapult));
        off_catapultBoulderPrefab = FieldOffset(cCatapult, "boulderPrefab");
        off_catapultBoulderData   = FieldOffset(cCatapult, "_boulderData");
    }
    void* cLaunchable = FindClass("Assembly-CSharp", "", "Launchable");
    if (cLaunchable) {
        g_typeLaunchable = il2cpp_type_get_object(il2cpp_class_get_type(cLaunchable));
        off_launchedByEnemies = FieldOffset(cLaunchable, "launchedByEnemies");
        if (!off_launchedByEnemies) off_launchedByEnemies = FieldOffset(cLaunchable, "_launchedByEnemies");
        mi_Launch = FindMethod(cLaunchable, "Launch", 2);
        fn_Launch = (t_Launch)MethodPtr(mi_Launch);
        mi_GetRigidbody = FindMethod(cLaunchable, "get_rigidbody", 0);
        fn_GetRigidbody = (t_GetRigidbody)MethodPtr(mi_GetRigidbody);
    }
    void* cUtil = FindClass("Assembly-CSharp", "", "Util");
    if (cUtil) {
        mi_ProjForce = FindMethod(cUtil, "GetProjectileForce", 5);
        fn_ProjForce = (t_GetProjectileForce)MethodPtr(mi_ProjForce);
    }
    void* cPhysics2D = FindClass("UnityEngine.Physics2DModule", "UnityEngine", "Physics2D");
    if (cPhysics2D) {
        mi_Gravity = FindMethod(cPhysics2D, "get_gravity", 0);
        fn_Gravity = (t_GetGravity)MethodPtr(mi_Gravity);
    }
    void* cRB2D = FindClass("UnityEngine.Physics2DModule", "UnityEngine", "Rigidbody2D");
    if (cRB2D) {
        mi_GravityScale = FindMethod(cRB2D, "get_gravityScale", 0);
        fn_GravityScale = (t_GetGravityScale)MethodPtr(mi_GravityScale);
    }

    // Entity types for cheats
    void* cEnemy = FindClass("Assembly-CSharp", "", "Enemy");
    if (cEnemy) g_typeEnemy = il2cpp_type_get_object(il2cpp_class_get_type(cEnemy));
    void* cPortal = FindClass("Assembly-CSharp", "", "Portal");
    if (cPortal) g_typePortal = il2cpp_type_get_object(il2cpp_class_get_type(cPortal));
    void* cBeggar = FindClass("Assembly-CSharp", "", "Beggar");
    if (cBeggar) g_typeBeggar = il2cpp_type_get_object(il2cpp_class_get_type(cBeggar));
    void* cArcher = FindClass("Assembly-CSharp", "", "Archer");
    if (cArcher) g_typeArcher = il2cpp_type_get_object(il2cpp_class_get_type(cArcher));
    void* cKnight = FindClass("Assembly-CSharp", "", "Knight");
    if (cKnight) g_typeKnight = il2cpp_type_get_object(il2cpp_class_get_type(cKnight));

    extern void InitDroppableCurrencyCache();
    InitDroppableCurrencyCache();

    InitHardFeatures();
    InitLabFeatures();
    extern void InitMonitorReader();
    InitMonitorReader();

    EndHookBatch();
    Log("InitFeatures: complete!");
}

int GetGameState() {
    if (g_isExiting) return -1;

    static SRWLOCK s_gsInitLock = SRWLOCK_INIT;
    static void* s_cMgr = nullptr;
    static void* s_mi_get_Inst = nullptr;
    static void* s_mi_get_game = nullptr;
    static size_t s_off_game = 0;
    static void* s_mi_get_state = nullptr;
    static std::atomic<bool> s_inited{false};
    if (!s_inited.load(std::memory_order_acquire)) {
        AcquireSRWLockExclusive(&s_gsInitLock);
        if (!s_inited.load(std::memory_order_relaxed)) {
            s_cMgr = FindClass("Assembly-CSharp", "", "Managers");
            if (s_cMgr) {
                s_mi_get_Inst = FindMethod(s_cMgr, "get_Inst", 0);
                s_mi_get_game = FindMethod(s_cMgr, "get_game", 0);
                s_off_game = FieldOffset(s_cMgr, "game");
                if (!s_off_game) s_off_game = FieldOffset(s_cMgr, "_game");
                if (!s_off_game) s_off_game = FieldOffset(s_cMgr, "<game>k__BackingField");
            }
            void* cGame = FindClass("Assembly-CSharp", "", "Game");
            if (cGame) {
                s_mi_get_state = FindMethod(cGame, "get_state", 0);
            }
            s_inited.store(true, std::memory_order_release);
        }
        ReleaseSRWLockExclusive(&s_gsInitLock);
    }

    if (!s_mi_get_Inst) return 2; // fallback Playing if unresolved
    typedef void* (*t_get_Inst)(const void*);
    void* mgr = ((t_get_Inst)MethodPtr(s_mi_get_Inst))(s_mi_get_Inst);
    if (!mgr || *(void**)((char*)mgr + 0x10) == nullptr) return -1;

    void* game = nullptr;
    if (s_mi_get_game) {
        typedef void* (*t_get_game)(void*, const void*);
        game = ((t_get_game)MethodPtr(s_mi_get_game))(mgr, s_mi_get_game);
    }
    if (!game && s_off_game) {
        game = *(void**)((char*)mgr + s_off_game);
    }
    if (!game || *(void**)((char*)game + 0x10) == nullptr) return -1;

    if (s_mi_get_state) {
        typedef int (*t_get_state)(void*, const void*);
        return ((t_get_state)MethodPtr(s_mi_get_state))(game, s_mi_get_state);
    }
    return 2;
}

bool IsGamePlaying() {
    int state = GetGameState();
    // Game.State: Playing = 2, NetworkClientPlaying = 64
    return (state == 2 || state == 64);
}

void* GetCurrentPlayer() {
    if (g_isExiting || !IsGamePlaying()) {
        g_currentPlayer = nullptr;
        g_playerMovers[0] = nullptr;
        return nullptr;
    }
    if (IsUnityObjectAlive(g_currentPlayer)) {
        return g_currentPlayer;
    }
    g_currentPlayer = nullptr;
    g_playerMovers[0] = nullptr;

    static void* s_cMgr = nullptr;
    static void* s_mi_get_Inst = nullptr;
    static void* s_mi_get_kingdom = nullptr;
    static size_t s_off_kingdom = 0;
    static void* s_mi_GetPlayer = nullptr;
    static size_t s_off_playerOne = 0;
    static bool s_pInit = false;
    if (!s_pInit) {
        s_cMgr = FindClass("Assembly-CSharp", "", "Managers");
        if (s_cMgr) {
            s_mi_get_Inst = FindMethod(s_cMgr, "get_Inst", 0);
            s_mi_get_kingdom = FindMethod(s_cMgr, "get_kingdom", 0);
            s_off_kingdom = FieldOffset(s_cMgr, "kingdom");
            if (!s_off_kingdom) s_off_kingdom = FieldOffset(s_cMgr, "_kingdom");
            if (!s_off_kingdom) s_off_kingdom = FieldOffset(s_cMgr, "<kingdom>k__BackingField");
        }
        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        if (cKingdom) {
            s_mi_GetPlayer = FindMethod(cKingdom, "GetPlayer", 1);
            s_off_playerOne = FieldOffset(cKingdom, "playerOne");
            if (!s_off_playerOne) s_off_playerOne = FieldOffset(cKingdom, "_playerOne");
            if (!s_off_playerOne) s_off_playerOne = FieldOffset(cKingdom, "<playerOne>k__BackingField");
        }
        s_pInit = true;
    }

    if (s_mi_get_Inst) {
        typedef void* (*t_get_Inst)(const void*);
        void* mgr = ((t_get_Inst)MethodPtr(s_mi_get_Inst))(s_mi_get_Inst);
        if (mgr) {
            void* k = nullptr;
            if (s_mi_get_kingdom) {
                typedef void* (*t_get_k)(void*, const void*);
                k = ((t_get_k)MethodPtr(s_mi_get_kingdom))(mgr, s_mi_get_kingdom);
            }
            if (!k && s_off_kingdom) {
                k = *(void**)((char*)mgr + s_off_kingdom);
            }
            if (k) {
                if (s_mi_GetPlayer) {
                    typedef void* (*t_GetPlayer)(void*, int, const void*);
                    int pIdx = 0;
                    void* p = ((t_GetPlayer)MethodPtr(s_mi_GetPlayer))(k, pIdx, s_mi_GetPlayer);
                    if (p) {
                        g_currentPlayer = p;
                        return p;
                    }
                }
                if (s_off_playerOne) {
                    void* p1 = *(void**)((char*)k + s_off_playerOne);
                    if (p1) {
                        g_currentPlayer = p1;
                        return p1;
                    }
                }
            }
        }
    }
    return nullptr;
}

void* GetPlayerWallet() {
    void* p = g_currentPlayer ? g_currentPlayer : GetCurrentPlayer();
    if (!p) return nullptr;
    static void* mi_get_wallet = nullptr;
    static size_t off_wallet = 0;
    static bool resolved = false;
    if (!resolved) {
        void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
        if (cPlayer) {
            mi_get_wallet = FindMethod(cPlayer, "get_wallet", 0);
            off_wallet = FieldOffset(cPlayer, "<wallet>k__BackingField");
            if (!off_wallet) off_wallet = FieldOffset(cPlayer, "_wallet");
            if (!off_wallet) off_wallet = FieldOffset(cPlayer, "wallet");
        }
        resolved = true;
    }
    if (mi_get_wallet) {
        typedef void* (*t_get_wallet)(void*, const void*);
        void* w = ((t_get_wallet)MethodPtr(mi_get_wallet))(p, mi_get_wallet);
        if (w) return w;
    }
    if (off_wallet) {
        return *(void**)((char*)p + off_wallet);
    }
    return nullptr;
}

static void* mi_AddCurrency = nullptr;
static void* mi_RemoveCurrency = nullptr;
static void* mi_AllowGrabCurrency = nullptr;
static void* mi_set_Coins = nullptr;
static void* mi_get_Coins = nullptr;
static void* mi_set_Gems = nullptr;
static void* mi_get_Gems = nullptr;
static bool s_walletMethodsInited = false;

static void EnsureWalletMethods() {
    if (s_walletMethodsInited) return;
    void* cWallet = FindClass("Assembly-CSharp", "", "Wallet");
    if (cWallet) {
        mi_AddCurrency       = FindMethod(cWallet, "AddCurrency", 2);
        mi_RemoveCurrency    = FindMethod(cWallet, "RemoveCurrency", 2);
        mi_AllowGrabCurrency = FindMethod(cWallet, "AllowGrabCurrency", 0);
        mi_set_Coins         = FindMethod(cWallet, "set_Coins", 1);
        mi_get_Coins         = FindMethod(cWallet, "get_Coins", 0);
        mi_set_Gems          = FindMethod(cWallet, "set_Gems", 1);
        mi_get_Gems          = FindMethod(cWallet, "get_Gems", 0);
    }
    s_walletMethodsInited = true;
}

static void DoDropCoins(int count) {
    EnsureAttached();
    if (!g_currentPlayer || !fn_SpawnCurrency || !fn_Drop || !fn_get_transform || !fn_get_gameObject) {
        LogAction("DropCoins", LogType::Error, "Failed: Player or Currency API unavailable");
        return;
    }
    void* tr = fn_get_transform(g_currentPlayer, mi_get_transform);
    void* go = fn_get_gameObject(g_currentPlayer, mi_get_gameObject);
    if (!tr || !go) {
        LogAction("DropCoins", LogType::Error, "Failed: Player Transform or GameObject null");
        return;
    }

    Vector3 pos = fn_get_position(tr, mi_get_position);
    pos.y += 1.0f;
    Quaternion rot{ 0, 0, 0, 1 };

    int dropped = 0;
    for (int i = 0; i < count; i++) {
        void* coin = fn_SpawnCurrency(0 /*Coins*/, pos, rot, nullptr, mi_SpawnCurrency);
        if (!coin) continue;
        Vector2 force{ ((rand() % 600) - 300) / 100.0f, 3.0f + (rand() % 300) / 100.0f };
        Vector2 offset{ 0, 0 };
        fn_Drop(coin, go, force, offset, 1, false, false, false, mi_Drop);
        dropped++;
    }
    if (dropped > 0) {
        LogAction("DropCoins", LogType::Success, "Dropped %d/%d coins at (%.1f, %.1f)", dropped, count, pos.x, pos.y);
    } else {
        LogAction("DropCoins", LogType::Error, "Failed: SpawnCurrency returned null for all %d coin attempts", count);
    }
}

void DropCoins(int count) {
    QueueAction([count]() { DoDropCoins(count); });
}

static void DoAddCoinsDirect(int count) {
    EnsureAttached();
    EnsureWalletMethods();
    void* wallet = GetPlayerWallet();
    if (wallet) {
        int targetCap = g_config.bigBag ? GetBigBagCapacity() : 38;
        int cur = ReadWalletCoins(wallet);
        int canFit = (targetCap > cur) ? (targetCap - cur) : 0;
        int toBag = (count <= canFit) ? count : canFit;
        int toGround = count - toBag;

        if (toBag > 0) {
            if (mi_AddCurrency) {
                typedef void (*t_AddCurrency)(void*, int, int, const void*);
                ((t_AddCurrency)MethodPtr(mi_AddCurrency))(wallet, 0 /*Coins*/, toBag, mi_AddCurrency);
            } else if (mi_set_Coins && mi_get_Coins) {
                typedef void (*t_set_Coins)(void*, int, const void*);
                ((t_set_Coins)MethodPtr(mi_set_Coins))(wallet, cur + toBag, mi_set_Coins);
            }
        }
        if (toGround > 0) {
            DoDropCoins(toGround);
        }
        LogAction("AddCoins", LogType::Success, "Added %d coins to purse%s", toBag, toGround > 0 ? " (overflow dropped on ground)" : "");
        return;
    }
    // Fallback if wallet reflection not available
    DoDropCoins(count);
}

void AddCoins(int count) {
    QueueAction([count]() { DoAddCoinsDirect(count); });
}

static void DoAddGems(int count) {
    EnsureAttached();
    if (!g_currentPlayer || !fn_SpawnCurrency || !fn_Drop || !fn_get_transform || !fn_get_gameObject) {
        LogAction("AddGems", LogType::Error, "Failed: Player or Currency API unavailable");
        return;
    }
    void* tr = fn_get_transform(g_currentPlayer, mi_get_transform);
    void* go = fn_get_gameObject(g_currentPlayer, mi_get_gameObject);
    if (!tr || !go) {
        LogAction("AddGems", LogType::Error, "Failed: Player Transform or GameObject null");
        return;
    }

    Vector3 pos = fn_get_position(tr, mi_get_position);
    pos.y += 1.0f;
    Quaternion rot{ 0, 0, 0, 1 };

    int dropped = 0;
    for (int i = 0; i < count; i++) {
        void* gem = fn_SpawnCurrency(1 /*Gems*/, pos, rot, nullptr, mi_SpawnCurrency);
        if (!gem) continue;
        Vector2 force{ ((rand() % 400) - 200) / 100.0f, 2.5f + (rand() % 200) / 100.0f };
        Vector2 offset{ 0, 0 };
        fn_Drop(gem, go, force, offset, 1, false, false, false, mi_Drop);
        dropped++;
    }
    if (dropped > 0) {
        LogAction("AddGems", LogType::Success, "Dropped %d/%d gems at (%.1f, %.1f)", dropped, count, pos.x, pos.y);
    } else {
        LogAction("AddGems", LogType::Error, "Failed: SpawnCurrency returned null for all %d gem attempts", count);
    }
}

static void DoAddGemsDirect(int count) {
    EnsureAttached();
    EnsureWalletMethods();
    void* wallet = GetPlayerWallet();
    if (wallet) {
        if (mi_AddCurrency) {
            typedef void (*t_AddCurrency)(void*, int, int, const void*);
            ((t_AddCurrency)MethodPtr(mi_AddCurrency))(wallet, 1 /*Gems*/, count, mi_AddCurrency);
            LogAction("AddGems", LogType::Success, "Added %d gems directly into purse", count);
            return;
        } else if (mi_set_Gems && mi_get_Gems) {
            typedef int  (*t_get_Gems)(void*, const void*);
            typedef void (*t_set_Gems)(void*, int, const void*);
            int cur = ((t_get_Gems)MethodPtr(mi_get_Gems))(wallet, mi_get_Gems);
            ((t_set_Gems)MethodPtr(mi_set_Gems))(wallet, cur + count, mi_set_Gems);
            LogAction("AddGems", LogType::Success, "Added %d gems directly into purse (total: %d)", count, cur + count);
            return;
        }
    }
    DoAddGems(count);
}

void AddGems(int count) {
    QueueAction([count]() { DoAddGemsDirect(count); });
}

void DropGems(int count) {
    QueueAction([count]() { DoAddGems(count); });
}

void FillWallet() {
    QueueAction([]() {
        EnsureAttached();
        EnsureWalletMethods();
        void* wallet = GetPlayerWallet();
        int targetCap = g_config.bigBag ? GetBigBagCapacity() : 38;
        int curCoins = wallet ? ReadWalletCoins(wallet) : 0;
        int toAdd = (targetCap > curCoins) ? (targetCap - curCoins) : 0;
        if (toAdd > 0) {
            DoAddCoinsDirect(toAdd);
            LogAction("FillWallet", LogType::Success, "Filled wallet with %d coins to bag capacity (%d)", toAdd, targetCap);
        } else {
            LogAction("FillWallet", LogType::Info, "Wallet is already full (%d/%d coins)", curCoins, targetCap);
        }
    });
}

static void DoClearPlayerBag() {
    EnsureAttached();
    EnsureWalletMethods();
    void* wallet = GetPlayerWallet();
    if (!wallet) {
        LogAction("ClearBag", LogType::Error, "Failed: Player wallet instance not found");
        return;
    }

    int coins = 0, gems = 0;
    if (mi_get_Coins) {
        typedef int (*t_get_Coins)(void*, const void*);
        coins = ((t_get_Coins)MethodPtr(mi_get_Coins))(wallet, mi_get_Coins);
    }
    if (mi_get_Gems) {
        typedef int (*t_get_Gems)(void*, const void*);
        gems = ((t_get_Gems)MethodPtr(mi_get_Gems))(wallet, mi_get_Gems);
    }

    typedef void (*t_RemoveCurrency)(void*, int, int, const void*);
    if (mi_RemoveCurrency) {
        if (coins > 0) ((t_RemoveCurrency)MethodPtr(mi_RemoveCurrency))(wallet, 0 /*Coins*/, coins, mi_RemoveCurrency);
        if (gems > 0)  ((t_RemoveCurrency)MethodPtr(mi_RemoveCurrency))(wallet, 1 /*Gems*/, gems, mi_RemoveCurrency);
    } else {
        if (mi_set_Coins) {
            typedef void (*t_set_Coins)(void*, int, const void*);
            ((t_set_Coins)MethodPtr(mi_set_Coins))(wallet, 0, mi_set_Coins);
        }
        if (mi_set_Gems) {
            typedef void (*t_set_Gems)(void*, int, const void*);
            ((t_set_Gems)MethodPtr(mi_set_Gems))(wallet, 0, mi_set_Gems);
        }
    }

    // Ensure grabbing and collection remain enabled so paying/building never breaks
    if (mi_AllowGrabCurrency) {
        typedef void (*t_AllowGrab)(void*, const void*);
        ((t_AllowGrab)MethodPtr(mi_AllowGrabCurrency))(wallet, mi_AllowGrabCurrency);
    }
    void* cWallet = FindClass("Assembly-CSharp", "", "Wallet");
    if (cWallet) {
        size_t off_allowCollect = FieldOffset(cWallet, "AllowCollect");
        if (off_allowCollect) {
            *(bool*)((char*)wallet + off_allowCollect) = true;
        }
    }

    LogAction("ClearBag", LogType::Success, "Cleared %d coins and %d gems from purse", coins, gems);
}

void ClearPlayerBag() {
    QueueAction([]() { DoClearPlayerBag(); });
}

static void DoKillAllEnemies() {
    EnsureAttached();
    if (!fn_FindAll || !g_typeEnemy) {
        LogAction("KillAllEnemies", LogType::Error, "Failed: Enemy type or FindAll API not available");
        return;
    }
    void* arr = fn_FindAll(g_typeEnemy, mi_FindAll);
    if (!arr) {
        LogAction("KillAllEnemies", LogType::Info, "No enemies found in scene");
        return;
    }

    unsigned count = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    int killed = 0;

    void* cDamageable = FindClass("Assembly-CSharp", "", "Damageable");
    void* cEnemy = FindClass("Assembly-CSharp", "", "Enemy");
    void* mi_DestroyNow = cDamageable ? FindMethod(cDamageable, "DestroyNow", 0) : nullptr;
    void* mi_ReceiveFatal = cDamageable ? FindMethod(cDamageable, "ReceiveFatalDamage", 2) : nullptr;
    void* mi_Despawn = cEnemy ? FindMethod(cEnemy, "Despawn", 2) : nullptr;

    typedef void (*t_DestroyNow)(void*, const void*);
    typedef void (*t_ReceiveFatal)(void*, void*, int, const void*);
    typedef void (*t_Despawn)(void*, float, bool, const void*);

    void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
    void* mi_DestroyObj = cObj ? FindMethod(cObj, "Destroy", 1) : nullptr;
    typedef void (*t_DestroyObj)(void*, const void*);

    for (unsigned i = 0; i < count; i++) {
        if (!items[i]) continue;
        void* go = fn_get_gameObject ? fn_get_gameObject(items[i], mi_get_gameObject) : nullptr;
        if (!go) continue;
        if (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier)) continue;

        bool done = false;
        if (cDamageable && fn_GetComponent) {
            void* dmg = fn_GetComponent(go, il2cpp_type_get_object(il2cpp_class_get_type(cDamageable)), mi_GetComponent);
            if (dmg) {
                if (mi_DestroyNow) {
                    ((t_DestroyNow)MethodPtr(mi_DestroyNow))(dmg, mi_DestroyNow);
                    done = true;
                } else if (mi_ReceiveFatal) {
                    ((t_ReceiveFatal)MethodPtr(mi_ReceiveFatal))(dmg, nullptr, 0, mi_ReceiveFatal);
                    done = true;
                }
            }
        }
        if (!done && mi_Despawn) {
            ((t_Despawn)MethodPtr(mi_Despawn))(items[i], 0.0f, true, mi_Despawn);
            done = true;
        }
        if (!done && mi_DestroyObj) {
            ((t_DestroyObj)MethodPtr(mi_DestroyObj))(go, mi_DestroyObj);
            done = true;
        }
        if (done) killed++;
    }
    LogAction("KillAllEnemies", LogType::Success, "Dispatched %d active enemies (scanned %u objects)", killed, count);
}

void KillAllEnemies() {
    QueueAction([]() { DoKillAllEnemies(); });
}

static void DoDestroyAllPortals() {
    EnsureAttached();
    if (!fn_FindAll || !g_typePortal) {
        LogAction("DestroyAllPortals", LogType::Error, "Failed: Portal type or FindAll API not available");
        return;
    }
    void* arr = fn_FindAll(g_typePortal, mi_FindAll);
    if (!arr) {
        LogAction("DestroyAllPortals", LogType::Info, "No portals found in scene");
        return;
    }

    unsigned count = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    int destroyed = 0;
    void* cPortal = FindClass("Assembly-CSharp", "", "Portal");
    size_t off_pDmg = cPortal ? FieldOffset(cPortal, "_damageable") : 0;
    void* mi_SetDestroyed = cPortal ? FindMethod(cPortal, "SetDestroyed", 1) : nullptr;
    void* mi_OnDeath = cPortal ? FindMethod(cPortal, "HandleOnDeath", 1) : nullptr;

    void* cDmg = FindClass("Assembly-CSharp", "", "Damageable");
    void* mi_FatalDmg = cDmg ? FindMethod(cDmg, "ReceiveFatalDamage", 2) : nullptr;
    void* mi_DestroyNow = cDmg ? FindMethod(cDmg, "DestroyNow", 0) : nullptr;

    for (unsigned i = 0; i < count; i++) {
        if (!items[i]) continue;
        void* pDmgObj = off_pDmg ? *(void**)((char*)items[i] + off_pDmg) : nullptr;
        if (pDmgObj) {
            if (mi_FatalDmg) {
                void* nullArg = nullptr;
                int src = 0;
                void* fArgs[2] = { nullArg, &src };
                il2cpp_runtime_invoke(mi_FatalDmg, pDmgObj, fArgs, nullptr);
            } else if (mi_DestroyNow) {
                il2cpp_runtime_invoke(mi_DestroyNow, pDmgObj, nullptr, nullptr);
            }
        }
        if (mi_OnDeath) {
            void* nullArg = nullptr;
            void* dArgs[1] = { nullArg };
            il2cpp_runtime_invoke(mi_OnDeath, items[i], dArgs, nullptr);
        }
        if (mi_SetDestroyed) {
            bool d = true;
            void* sArgs[1] = { &d };
            il2cpp_runtime_invoke(mi_SetDestroyed, items[i], sArgs, nullptr);
        }
        destroyed++;
    }
    if (destroyed > 0) {
        extern void InvalidateMapPois();
        InvalidateMapPois();
    }
    LogAction("DestroyAllPortals", LogType::Success, "Destroyed %d portals (scanned %u portals)", destroyed, count);
}

void DestroyAllPortals() {
    QueueAction([]() { DoDestroyAllPortals(); });
}

static void* GetCharacterPromoteMethod() {
    static void* s_miPromote = nullptr;
    if (s_miPromote) return s_miPromote;

    void* cChar = FindClass("Assembly-CSharp", "", "Character");
    if (!cChar) return nullptr;

    s_miPromote = FindMethodByParam(cChar, "Promote", 2, "String");
    if (!s_miPromote) s_miPromote = FindMethodByParam(cChar, "Promote", 2, "newTag");
    if (!s_miPromote && il2cpp_class_get_methods) {
        void* iter = nullptr;
        void* m = nullptr;
        while ((m = il2cpp_class_get_methods(cChar, &iter)) != nullptr) {
            if (strcmp(il2cpp_method_get_name(m), "Promote") == 0 && (int)il2cpp_method_get_param_count(m) == 2) {
                void* ptype = il2cpp_method_get_param ? il2cpp_method_get_param(m, 0) : nullptr;
                char* tname = (ptype && il2cpp_type_get_name) ? il2cpp_type_get_name(ptype) : nullptr;
                if (tname && strstr(tname, "String")) {
                    s_miPromote = m;
                    break;
                }
            }
        }
    }
    return s_miPromote;
}

static void DoRecruitAllVagrants() {
    EnsureAttached();
    if (!fn_FindAll) {
        LogAction("RecruitVagrants", LogType::Error, "Failed: FindAll API not available");
        return;
    }

    void* cBeggar = FindClass("Assembly-CSharp", "", "Beggar");
    void* cChar = FindClass("Assembly-CSharp", "", "Character");
    void* cBehaviour = FindClass("UnityEngine.CoreModule", "UnityEngine", "Behaviour");
    void* mi_set_enabled = cBehaviour ? FindMethod(cBehaviour, "set_enabled", 1) : nullptr;

    void* tCharObj = (cChar && il2cpp_class_get_type && il2cpp_type_get_object) ?
                     il2cpp_type_get_object(il2cpp_class_get_type(cChar)) : nullptr;
    void* tBeggarObj = (cBeggar && il2cpp_class_get_type && il2cpp_type_get_object) ?
                       il2cpp_type_get_object(il2cpp_class_get_type(cBeggar)) : g_typeBeggar;

    size_t off_char = cBeggar ? FieldOffset(cBeggar, "_character") : 0;

    void* mi_Promote = GetCharacterPromoteMethod();
    if (!mi_Promote) {
        LogAction("RecruitVagrants", LogType::Error, "Failed: Character.Promote method not resolved");
        return;
    }

    void* mi_UpgradeFX = cChar ? FindMethod(cChar, "UpgradeTransitionFX", 0) : nullptr;
    void* peasantStr = il2cpp_string_new("Peasant");
    std::vector<void*> beggarsToRecruit;

    // 1. Gather beggars from Kingdom._beggars HashSet
    void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
    if (cMgr) {
        void* mi_Inst = FindMethod(cMgr, "get_Inst", 0);
        if (mi_Inst) {
            typedef void* (*t_get_Inst)(const void*);
            void* mgr = ((t_get_Inst)MethodPtr(mi_Inst))(mi_Inst);
            if (mgr && IsUnityObjectAlive(mgr)) {
                void* mi_k = FindMethod(cMgr, "get_kingdom", 0);
                typedef void* (*t_get_k)(void*, const void*);
                void* kingdom = mi_k ? ((t_get_k)MethodPtr(mi_k))(mgr, mi_k) : nullptr;
                if (!kingdom) {
                    size_t off_k = FieldOffset(cMgr, "<kingdom>k__BackingField");
                    if (!off_k) off_k = FieldOffset(cMgr, "_kingdom");
                    if (!off_k) off_k = FieldOffset(cMgr, "kingdom");
                    if (off_k) kingdom = *(void**)((char*)mgr + off_k);
                }
                void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
                if (kingdom && cKingdom && IsUnityObjectAlive(kingdom)) {
                    size_t off_beggars = FieldOffset(cKingdom, "_beggars");
                    if (!off_beggars) off_beggars = FieldOffset(cKingdom, "<Beggars>k__BackingField");
                    if (off_beggars) {
                        void* hs = *(void**)((char*)kingdom + off_beggars);
                        if (hs) {
                            void* hsKlass = *(void**)hs;
                            size_t off_slots = FieldOffset(hsKlass, "m_slots");
                            size_t off_last = FieldOffset(hsKlass, "m_lastIndex");
                            if (!off_slots) off_slots = FieldOffset(hsKlass, "_slots");
                            if (!off_last) off_last = FieldOffset(hsKlass, "_lastIndex");
                            if (off_slots && off_last) {
                                void* slotsArr = *(void**)((char*)hs + off_slots);
                                int lastIdx = *(int*)((char*)hs + off_last);
                                if (slotsArr && lastIdx > 0) {
                                    size_t slotSz = 16;
                                    char* baseSlots = (char*)slotsArr + 0x20;
                                    for (int s = 0; s < lastIdx; ++s) {
                                        char* slot = baseSlots + s * slotSz;
                                        int hashCode = *(int*)(slot + 0);
                                        if (hashCode < 0) continue;
                                        void* b = *(void**)(slot + 8);
                                        if (b && IsUnityObjectAlive(b)) {
                                            beggarsToRecruit.push_back(b);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // 2. Gather from active scene FindAll(Beggar) to ensure no scene vagrants are missed
    if (tBeggarObj && fn_FindAll) {
        void* arr = fn_FindAll(tBeggarObj, mi_FindAll);
        if (arr) {
            unsigned count = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < count; i++) {
                if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                bool alreadyIn = false;
                for (void* existing : beggarsToRecruit) {
                    if (existing == items[i]) { alreadyIn = true; break; }
                }
                if (!alreadyIn) {
                    beggarsToRecruit.push_back(items[i]);
                }
            }
        }
    }

    // 3. Gather from Resources.FindObjectsOfTypeAll(Beggar) to catch any unmanaged, demoted, or inactive beggars
    void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
    void* mi_FindAllRes = cRes ? FindMethod(cRes, "FindObjectsOfTypeAll", 1) : nullptr;
    if (mi_FindAllRes && tBeggarObj) {
        void* rArgs[1] = { tBeggarObj };
        void* rExc = nullptr;
        void* rArr = il2cpp_runtime_invoke(mi_FindAllRes, nullptr, rArgs, &rExc);
        if (rArr && !rExc) {
            unsigned rCount = il2cpp_array_length(rArr);
            void** rItems = (void**)((char*)rArr + 0x20);
            void* mi_get_scene = FindMethod(FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject"), "get_scene", 0);
            void* cScene = FindClass("UnityEngine.CoreModule", "UnityEngine.SceneManagement", "Scene");
            void* mi_scene_get_name = cScene ? FindMethod(cScene, "get_name", 0) : nullptr;

            for (unsigned i = 0; i < rCount; i++) {
                if (!rItems[i] || !IsUnityObjectAlive(rItems[i])) continue;
                void* rGO = fn_get_gameObject ? fn_get_gameObject(rItems[i], mi_get_gameObject) : nullptr;
                if (!rGO) continue;

                // Verify it belongs to an active scene and is not an uninstantiated asset prefab
                if (mi_get_scene && mi_scene_get_name) {
                    void* scExc = nullptr;
                    void* scObj = il2cpp_runtime_invoke(mi_get_scene, rGO, nullptr, &scExc);
                    if (scObj && !scExc) {
                        void* scNameObj = il2cpp_runtime_invoke(mi_scene_get_name, scObj, nullptr, &scExc);
                        if (scNameObj && !scExc) {
                            int scLen = *(int*)((char*)scNameObj + 0x10);
                            if (scLen <= 0) continue; // asset prefab, skip
                        }
                    }
                }

                bool alreadyIn = false;
                for (void* existing : beggarsToRecruit) {
                    if (existing == rItems[i]) { alreadyIn = true; break; }
                }
                if (!alreadyIn) {
                    beggarsToRecruit.push_back(rItems[i]);
                }
            }
        }
    }

    // 4. Promote all found Beggars to free unemployed citizens (Peasant)
    int recruited = 0;
    for (void* beggar : beggarsToRecruit) {
        if (!beggar || !IsUnityObjectAlive(beggar)) continue;

        void* go = fn_get_gameObject ? fn_get_gameObject(beggar, mi_get_gameObject) : nullptr;
        if (!go || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) continue;

        // Ensure Beggar component is active and enabled so they can naturally process coins
        if (mi_set_enabled) {
            bool bTrue = true;
            void* sArgs[1] = { &bTrue };
            il2cpp_runtime_invoke(mi_set_enabled, beggar, sArgs, nullptr);
        }

        void* ch = off_char ? *(void**)((char*)beggar + off_char) : nullptr;
        if (!ch && tCharObj && fn_GetComponent) {
            ch = fn_GetComponent(go, tCharObj, mi_GetComponent);
        }

        // Direct promote to Peasant (free citizen)
        if (ch && mi_Promote && peasantStr) {
            void* args[2] = { peasantStr, nullptr };
            void* exc = nullptr;
            void* newChar = il2cpp_runtime_invoke(mi_Promote, ch, args, &exc);
            if (!exc) {
                if (newChar && mi_UpgradeFX) {
                    il2cpp_runtime_invoke(mi_UpgradeFX, newChar, nullptr, nullptr);
                }
                recruited++;
            }
        }
    }

    extern void InvalidateMonitorCensus();
    InvalidateMonitorCensus();

    int idlePeasants = 0;
    void* cPeasant = FindClass("Assembly-CSharp", "", "Peasant");
    if (cPeasant && fn_FindAll) {
        void* tPeasant = il2cpp_type_get_object(il2cpp_class_get_type(cPeasant));
        if (tPeasant) {
            void* pArr = fn_FindAll(tPeasant, mi_FindAll);
            if (pArr) idlePeasants = il2cpp_array_length(pArr);
        }
    }

    if (recruited > 0) {
        LogAction("RecruitVagrants", LogType::Success, TR_RAW("TOAST_RECRUIT_FMT"), recruited, recruited);
    } else if (idlePeasants > 0) {
        LogAction("RecruitVagrants", LogType::Info, "%s (%d)", TR_RAW("TOAST_RECRUIT_NONE"), idlePeasants);
    } else {
        LogAction("RecruitVagrants", LogType::Info, "%s", TR_RAW("TOAST_RECRUIT_NONE"));
    }
}

void RecruitAllVagrants() {
    QueueAction([]() { DoRecruitAllVagrants(); });
}

void MaxArmy() {
    LogAction("MaxArmy", LogType::Action, "Recruiting vagrants and deploying royal garrison reinforcements...");
    QueueAction([]() {
        DoRecruitAllVagrants();
        extern bool SpawnUnit(const char* tag, int amount, bool atCampfire);
        SpawnUnit("Archer", 4, true);
        SpawnUnit("Knight", 2, true);
    });
}

// ── DropTool: spawns an Archer bow, Builder hammer, Norse Round Shield, Pike, or Katana pickup ───
static void* FindToolPrefab(const char* toolName, int toolTypeIdx) {
    // toolTypeIdx: 0=Bow, 1=Hammer, 2=Shield, 3=Pike, 4=Katana, 5=Scythe(Farmer), 6=Javelin, 7=PapyrusScroll
    if (toolTypeIdx == 0 && s_cachedBowPrefab && IsUnityObjectAlive(s_cachedBowPrefab)) return s_cachedBowPrefab;
    if (toolTypeIdx == 1 && s_cachedHammerPrefab && IsUnityObjectAlive(s_cachedHammerPrefab)) return s_cachedHammerPrefab;
    if (toolTypeIdx == 2 && s_cachedShieldPrefab && IsUnityObjectAlive(s_cachedShieldPrefab)) return s_cachedShieldPrefab;
    if (toolTypeIdx == 3 && s_cachedPikePrefab && IsUnityObjectAlive(s_cachedPikePrefab)) return s_cachedPikePrefab;
    if (toolTypeIdx == 4 && s_cachedKatanaPrefab && IsUnityObjectAlive(s_cachedKatanaPrefab)) return s_cachedKatanaPrefab;
    if (toolTypeIdx == 5 && s_cachedScythePrefab && IsUnityObjectAlive(s_cachedScythePrefab)) return s_cachedScythePrefab;
    if (toolTypeIdx == 6 && s_cachedJavelinPrefab && IsUnityObjectAlive(s_cachedJavelinPrefab)) return s_cachedJavelinPrefab;
    if (toolTypeIdx == 7 && s_cachedPapyrusPrefab && IsUnityObjectAlive(s_cachedPapyrusPrefab)) return s_cachedPapyrusPrefab;

    void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
    void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
    if (!cRes || !cGO || !cObj) return nullptr;

    void* mi_FindAll = FindMethod(cRes, "FindObjectsOfTypeAll", 1);
    void* mi_GetName = FindMethod(cObj, "get_name", 0);
    if (!mi_FindAll || !mi_GetName) return nullptr;

    // 1. Check PayableShop.itemPrefab for matching shopType (reliable for DLC tools like Scythe/Javelin/Papyrus)
    int targetShopType = -1;
    if (toolTypeIdx == 5) targetShopType = 2;       // ShopType.Scythe
    else if (toolTypeIdx == 6) targetShopType = 16; // ShopType.JavelinShop
    else if (toolTypeIdx == 7) targetShopType = 15; // ShopType.ShopArtisan
    if (targetShopType >= 0 && fn_get_gameObject) {
        void* cShop = FindClass("Assembly-CSharp", "", "PayableShop");
        if (cShop) {
            size_t off_shopType = FieldOffset(cShop, "shopType");
            size_t off_itemPrefab = FieldOffset(cShop, "itemPrefab");
            if (off_shopType && off_itemPrefab) {
                void* tShop = il2cpp_type_get_object(il2cpp_class_get_type(cShop));
                void* sArgs[1] = { tShop };
                void* sExc = nullptr;
                void* sArr = il2cpp_runtime_invoke(mi_FindAll, nullptr, sArgs, &sExc);
                if (sArr && !sExc) {
                    unsigned sn = il2cpp_array_length(sArr);
                    void** sItems = (void**)((char*)sArr + 0x20);
                    for (unsigned i = 0; i < sn; i++) {
                        void* sh = sItems[i];
                        if (!sh || !IsUnityObjectAlive(sh)) continue;
                        if (*(int*)((char*)sh + off_shopType) == targetShopType) {
                            void* itemComp = *(void**)((char*)sh + off_itemPrefab);
                            if (itemComp && IsUnityObjectAlive(itemComp)) {
                                void* itemGo = fn_get_gameObject(itemComp, mi_get_gameObject);
                                if (itemGo && IsUnityObjectAlive(itemGo)) {
                                    if (toolTypeIdx == 5) s_cachedScythePrefab = itemGo;
                                    else if (toolTypeIdx == 6) s_cachedJavelinPrefab = itemGo;
                                    else if (toolTypeIdx == 7) s_cachedPapyrusPrefab = itemGo;
                                    return itemGo;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    typedef void* (*t_GetName)(void*, const void*);
    t_GetName fn_GetName = (t_GetName)MethodPtr(mi_GetName);

    void* tGO = il2cpp_type_get_object(il2cpp_class_get_type(cGO));
    void* args[1] = { tGO };
    void* exc = nullptr;
    void* arr = il2cpp_runtime_invoke(mi_FindAll, nullptr, args, &exc);
    if (!arr || exc) return nullptr;

    unsigned n = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);

    void* mi_get_scene = FindMethod(cGO, "get_scene", 0);
    void* cScene = FindClass("UnityEngine.CoreModule", "UnityEngine.SceneManagement", "Scene");
    void* mi_scene_get_name = cScene ? FindMethod(cScene, "get_name", 0) : nullptr;

    void* foundNorseShield = nullptr;
    void* foundGenShield = nullptr;

    for (unsigned i = 0; i < n; i++) {
        void* go = items[i];
        if (!go || !IsUnityObjectAlive(go)) continue;

        void* strObj = fn_GetName(go, mi_GetName);
        if (!strObj) continue;
        const wchar_t* wstr = (const wchar_t*)((char*)strObj + 0x14);
        int slen = *(int*)((char*)strObj + 0x10);
        if (slen <= 0 || slen > 128) continue;
        std::string name;
        for (int k = 0; k < slen; k++) name += (char)wstr[k];

        // Must not contain "(Clone)" or "Shop"
        if (name.find("(Clone)") != std::string::npos || name.find("Shop") != std::string::npos) continue;

        // Verify it is an asset prefab (scene name is null or empty)
        if (mi_get_scene && mi_scene_get_name) {
            void* scExc = nullptr;
            void* scObj = il2cpp_runtime_invoke(mi_get_scene, go, nullptr, &scExc);
            if (scObj && !scExc) {
                void* scNameObj = il2cpp_runtime_invoke(mi_scene_get_name, scObj, nullptr, &scExc);
                if (scNameObj && !scExc) {
                    int scLen = *(int*)((char*)scNameObj + 0x10);
                    if (scLen > 0) continue; // In an active scene, skip!
                }
            }
        }

        if (toolTypeIdx == 0 && name == "ToolBow") {
            s_cachedBowPrefab = go;
            return go;
        }
        if (toolTypeIdx == 1 && name == "ToolHammer") {
            s_cachedHammerPrefab = go;
            return go;
        }
        if (toolTypeIdx == 2) {
            if (name == "ToolNpcShield_norselands") {
                foundNorseShield = go;
            } else if (name == "ToolNpcShield" && !foundGenShield) {
                foundGenShield = go;
            }
        }
        if (toolTypeIdx == 3 && (name == "ToolPike" || name == "ToolSpear")) {
            s_cachedPikePrefab = go;
            return go;
        }
        if (toolTypeIdx == 4 && (name == "ToolKatana" || name == "ToolNinja" || name == "Katana")) {
            s_cachedKatanaPrefab = go;
            return go;
        }
        if (toolTypeIdx == 5 && (name == "ToolScythe" || name == "Scythe")) {
            s_cachedScythePrefab = go;
            return go;
        }
        if (toolTypeIdx == 6 && (name == "ToolJavelin" || name == "Javelin")) {
            s_cachedJavelinPrefab = go;
            return go;
        }
        if (toolTypeIdx == 7 && (name == "PapyrusScroll" || name == "ToolPapyrus" || name == "ToolPapyrusScroll")) {
            s_cachedPapyrusPrefab = go;
            return go;
        }
    }

    if (toolTypeIdx == 2) {
        if (foundNorseShield) {
            s_cachedShieldPrefab = foundNorseShield;
            return foundNorseShield;
        }
        if (foundGenShield) {
            s_cachedShieldPrefab = foundGenShield;
            return foundGenShield;
        }
    }

    return nullptr;
}

static void DoDropTool(const char* toolType) {
    EnsureAttached();
    if (!g_currentPlayer || !fn_get_transform || !fn_get_position) {
        LogAction("DropTool", LogType::Error, "Failed: Player Transform unavailable");
        return;
    }

    bool isShield  = (strcmp(toolType, "Shield") == 0);
    bool isArcher  = (strcmp(toolType, "Archer") == 0);
    bool isPike    = (strcmp(toolType, "Pike") == 0);
    bool isKatana  = (strcmp(toolType, "Katana") == 0);
    bool isFarmer  = (strcmp(toolType, "Farmer") == 0 || strcmp(toolType, "Scythe") == 0);
    bool isJavelin = (strcmp(toolType, "Javelin") == 0);
    bool isPapyrus = (strcmp(toolType, "Papyrus") == 0 || strcmp(toolType, "PapyrusScroll") == 0);

    const char* toolName = isShield ? "Shield" :
                           (isArcher ? "Bow" :
                           (isPike ? "Pike" :
                           (isKatana ? "Katana" :
                           (isFarmer ? "Scythe" :
                           (isJavelin ? "Javelin" :
                           (isPapyrus ? "PapyrusScroll" : "Hammer"))))));
    int toolTypeIdx = isShield ? 2 :
                      (isArcher ? 0 :
                      (isPike ? 3 :
                      (isKatana ? 4 :
                      (isFarmer ? 5 :
                      (isJavelin ? 6 :
                      (isPapyrus ? 7 : 1))))));

    int activeBiome = GetActiveBiomeIndex(); // 0=Medieval, 1=Shogun, 2=Deadlands, 3/4=Norse, 5=Olympus, 6=Egypt
    if (isKatana && activeBiome != 1) {
        LogAction("DropTool", LogType::Info, "%s", TR_RAW("TOAST_TOOL_BIOME_KATANA"));
        return;
    }
    if (isPike && activeBiome != 0 && activeBiome != 2 && activeBiome != 5 && activeBiome != 6) {
        LogAction("DropTool", LogType::Info, "%s", TR_RAW("TOAST_TOOL_BIOME_PIKE"));
        return;
    }
    if (isJavelin && activeBiome != 6) {
        LogAction("DropTool", LogType::Info, "%s", TR_RAW("TOAST_TOOL_BIOME_JAVELIN"));
        return;
    }
    if (isPapyrus && activeBiome != 6) {
        LogAction("DropTool", LogType::Info, "%s", TR_RAW("TOAST_TOOL_BIOME_PAPYRUS"));
        return;
    }

    void* tr = fn_get_transform(g_currentPlayer, mi_get_transform);
    if (!tr) {
        LogAction("DropTool", LogType::Error, "Failed: Player Transform null");
        return;
    }
    Vector3 pos = fn_get_position(tr, mi_get_position);

    // Direction calculation: spawn in front of monarch
    int dir = 1;
    if (g_playerMovers[0] && fn_GetDirection && mi_GetDirection) {
        dir = fn_GetDirection(g_playerMovers[0], mi_GetDirection);
    }
    float facing = (dir < 0) ? -1.0f : 1.0f;
    pos.x += facing * 2.0f;
    pos.y += 0.5f;

    std::vector<Vector3> targets;

    // For Shields: Target all unshielded citizens via NpcShieldUser in Norse Lands
    std::vector<void*> unshieldedUsers;
    std::vector<void*> papyrusTargets;
    int totalShieldCapableUsers = 0;
    if (isShield) {
        void* cNpcShieldUser = FindClass("Assembly-CSharp", "", "NpcShieldUser");
        void* mi_HasShield = cNpcShieldUser ? FindMethod(cNpcShieldUser, "HasShield", 0) : nullptr;
        typedef bool (*t_HasShield)(void*, const void*);
        t_HasShield fn_HasShield = mi_HasShield ? (t_HasShield)MethodPtr(mi_HasShield) : nullptr;
        size_t off_hasShield = cNpcShieldUser ? FieldOffset(cNpcShieldUser, "hasShield") : 0;
        size_t off_canPickup = cNpcShieldUser ? FieldOffset(cNpcShieldUser, "canPickupShield") : 0;

        if (cNpcShieldUser && fn_FindAll && fn_get_transform && fn_get_position) {
            void* tNpcShieldUser = il2cpp_type_get_object(il2cpp_class_get_type(cNpcShieldUser));
            if (tNpcShieldUser) {
                void* arr = fn_FindAll(tNpcShieldUser, mi_FindAll);
                if (arr) {
                    unsigned un = il2cpp_array_length(arr);
                    void** uItems = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < un; i++) {
                        void* nsu = uItems[i];
                        if (!nsu || !IsUnityObjectAlive(nsu)) continue;
                        void* uGO = fn_get_gameObject ? fn_get_gameObject(nsu, mi_get_gameObject) : nullptr;
                        if (!uGO || (fn_ActiveInHier && !fn_ActiveInHier(uGO, mi_ActiveInHier))) continue;

                        totalShieldCapableUsers++;

                        if (off_canPickup) {
                            *(bool*)((char*)nsu + off_canPickup) = true;
                        }

                        bool alreadyShielded = false;
                        if (fn_HasShield) {
                            alreadyShielded = fn_HasShield(nsu, mi_HasShield);
                        } else if (off_hasShield) {
                            alreadyShielded = *(bool*)((char*)nsu + off_hasShield);
                        }
                        if (alreadyShielded) continue;

                        void* uTr = fn_get_transform(nsu, mi_get_transform);
                        if (uTr) {
                            Vector3 uPos = fn_get_position(uTr, mi_get_position);
                            uPos.y += 0.6f;
                            targets.push_back(uPos);
                            unshieldedUsers.push_back(nsu);
                        }
                    }
                }
            }
        }

        if (totalShieldCapableUsers > 0 && targets.empty()) {
            LogAction("DropTool", LogType::Info, "All citizens already have Round Shields equipped");
            return;
        }
    } else if (isPapyrus) {
        // Target Workers and Farmers without hasPapyrus in Pharaoh Lands
        int totalEligible = 0;
        auto CollectPapyrusClass = [&](const char* clsName) {
            void* cls = FindClass("Assembly-CSharp", "", clsName);
            if (!cls || !fn_FindAll || !fn_get_transform || !fn_get_position) return;
            size_t off_hasPapyrus = FieldOffset(cls, "hasPapyrus");
            if (!off_hasPapyrus) off_hasPapyrus = FieldOffset(cls, "_hasPapyrus");
            if (!off_hasPapyrus) off_hasPapyrus = FieldOffset(cls, "<hasPapyrus>k__BackingField");
            void* tCls = il2cpp_type_get_object(il2cpp_class_get_type(cls));
            if (!tCls) return;
            void* arr = fn_FindAll(tCls, mi_FindAll);
            if (!arr) return;
            unsigned n = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < n; i++) {
                void* obj = items[i];
                if (!obj || !IsUnityObjectAlive(obj)) continue;
                void* go = fn_get_gameObject ? fn_get_gameObject(obj, mi_get_gameObject) : nullptr;
                if (!go || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) continue;
                totalEligible++;
                if (off_hasPapyrus && *(bool*)((char*)obj + off_hasPapyrus)) continue;
                void* trComp = fn_get_transform(obj, mi_get_transform);
                if (trComp) {
                    Vector3 pPos = fn_get_position(trComp, mi_get_position);
                    pPos.y += 1.0f;
                    targets.push_back(pPos);
                    papyrusTargets.push_back(obj);
                }
            }
        };
        CollectPapyrusClass("Worker");
        CollectPapyrusClass("Farmer");
        if (targets.empty()) {
            LogAction("DropTool", LogType::Info, "%s",
                      totalEligible > 0 ? TR_RAW("TOAST_ALL_HAVE_PAPYRUS") : TR_RAW("TOAST_NO_ARTISAN_TARGETS"));
            return;
        }
    } else {
        // Target idle Peasants for Bow / Hammer / Scythe / Pike / Katana / Javelin via O(1) UnitCacheManager
        extern void GetActivePeasants(std::vector<void*>& outPeasants);
        std::vector<void*> activePeasants;
        GetActivePeasants(activePeasants);
        if (fn_get_transform && fn_get_position) {
            for (void* pObj : activePeasants) {
                if (!pObj || !IsUnityObjectAlive(pObj)) continue;
                void* pTr = fn_get_transform(pObj, mi_get_transform);
                if (pTr) {
                    Vector3 pPos = fn_get_position(pTr, mi_get_position);
                    pPos.y += 1.2f;
                    targets.push_back(pPos);
                }
            }
        }
        if (targets.empty()) {
            LogAction("DropTool", LogType::Info, TR_RAW("TOAST_NO_PEASANTS"), toolName);
            return;
        }
    }

    bool droppedForCitizens = !targets.empty();

    void* prefab = FindToolPrefab(toolName, toolTypeIdx);
    if (prefab) {
        int dropCount = 0;
        void* cDrop = FindClass("Assembly-CSharp", "", "Droppable");
        void* tDrop = cDrop ? il2cpp_type_get_object(il2cpp_class_get_type(cDrop)) : nullptr;
        void* mi_Drop = cDrop ? FindMethod(cDrop, "Drop", 2) : nullptr;

        void* cWorker = isShield ? FindClass("Assembly-CSharp", "", "Worker") : nullptr;
        void* tWorker = cWorker ? il2cpp_type_get_object(il2cpp_class_get_type(cWorker)) : nullptr;
        void* mi_WorkerSetTarget = cWorker ? FindMethod(cWorker, "SetDroppableTarget", 1) : nullptr;
        size_t off_workerWork = cWorker ? FieldOffset(cWorker, "_currentWork") : 0;

        void* cArcher = isShield ? FindClass("Assembly-CSharp", "", "Archer") : nullptr;
        void* tArcher = cArcher ? il2cpp_type_get_object(il2cpp_class_get_type(cArcher)) : nullptr;
        void* mi_ArcherSetTarget = cArcher ? FindMethod(cArcher, "SetDroppableTarget", 1) : nullptr;

        void* cNpcShieldUser = isShield ? FindClass("Assembly-CSharp", "", "NpcShieldUser") : nullptr;
        void* mi_SetShieldEnabled = cNpcShieldUser ? FindMethod(cNpcShieldUser, "SetShieldEnabled", 2) : nullptr;

        void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
        void* mi_Instantiate = nullptr;
        if (cObj && il2cpp_class_get_methods && il2cpp_method_get_name && il2cpp_method_get_param_count && il2cpp_method_get_param && il2cpp_type_get_name) {
            void* iter = nullptr;
            while (void* m = il2cpp_class_get_methods(cObj, &iter)) {
                const char* mName = il2cpp_method_get_name(m);
                if (!mName || strcmp(mName, "Instantiate") != 0) continue;
                if (il2cpp_method_get_param_count(m) != 3) continue;
                void* p1 = il2cpp_method_get_param(m, 1);
                const char* p1Name = p1 ? il2cpp_type_get_name(p1) : nullptr;
                if (p1Name && strstr(p1Name, "Vector3")) {
                    mi_Instantiate = m;
                    break;
                }
            }
        }

        for (size_t idx = 0; idx < targets.size(); idx++) {
            const auto& tPos = targets[idx];
            void* nsuTarget = (isShield && idx < unshieldedUsers.size()) ? unshieldedUsers[idx] : nullptr;

            // If this is a Builder (Worker) who is currently busy constructing/chopping or a Farmer/Peasant,
            // equip their shield directly via NpcShieldUser.SetShieldEnabled(true, 0) if they cannot walk to a dropped shield,
            // or drop the shield AND assign SetDroppableTarget so idle builders/archers immediately pick it up!
            if (isShield && nsuTarget && IsUnityObjectAlive(nsuTarget) && fn_get_gameObject && fn_GetComponent) {
                void* uGO = fn_get_gameObject(nsuTarget, mi_get_gameObject);
                void* workerComp = (uGO && tWorker) ? fn_GetComponent(uGO, tWorker, mi_GetComponent) : nullptr;
                void* archerComp = (uGO && tArcher) ? fn_GetComponent(uGO, tArcher, mi_GetComponent) : nullptr;
                bool isBusyWorker = false;
                if (workerComp && off_workerWork) {
                    void* curWork = *(void**)((char*)workerComp + off_workerWork);
                    if (curWork != nullptr) isBusyWorker = true;
                }
                // If citizen is a busy Builder or a Farmer/Peasant (neither idle Worker nor Archer), directly enable their shield
                if ((isBusyWorker || (!workerComp && !archerComp)) && mi_SetShieldEnabled) {
                    bool bTrue = true;
                    int defHp = 0;
                    void* sArgs[2] = { &bTrue, &defHp };
                    void* sExc = nullptr;
                    il2cpp_runtime_invoke(mi_SetShieldEnabled, nsuTarget, sArgs, &sExc);
                    if (!sExc) {
                        dropCount++;
                        continue;
                    }
                }
            }

            void* spawned = nullptr;
            if (fn_SpawnGO) {
                spawned = fn_SpawnGO(prefab, tPos, Quaternion{0,0,0,1}, nullptr, true, true, false, mi_SpawnGO);
                if (!spawned) spawned = fn_SpawnGO(prefab, tPos, Quaternion{0,0,0,1}, nullptr, false, false, true, mi_SpawnGO);
            }
            if (!spawned && mi_Instantiate) {
                Quaternion q{0, 0, 0, 1};
                void* iArgs[3] = { prefab, (void*)&tPos, &q };
                void* iExc = nullptr;
                spawned = il2cpp_runtime_invoke(mi_Instantiate, nullptr, iArgs, &iExc);
            }

            if (spawned) {
                dropCount++;
                void* dropComp = (tDrop && fn_GetComponent) ? fn_GetComponent(spawned, tDrop, mi_GetComponent) : nullptr;
                if (dropComp && mi_Drop) {
                    Vector2 vel{ droppedForCitizens ? 0.0f : facing * 1.5f, droppedForCitizens ? 0.2f : 2.5f };
                    int policy = 0;
                    void* dArgs[2] = { &vel, &policy };
                    il2cpp_runtime_invoke(mi_Drop, dropComp, dArgs, nullptr);
                }

                // Direct idle Builders (Worker) and Archers to immediately claim the dropped shield
                if (isShield && dropComp && nsuTarget && IsUnityObjectAlive(nsuTarget) && fn_get_gameObject && fn_GetComponent) {
                    void* uGO = fn_get_gameObject(nsuTarget, mi_get_gameObject);
                    if (uGO) {
                        void* workerComp = tWorker ? fn_GetComponent(uGO, tWorker, mi_GetComponent) : nullptr;
                        if (workerComp && mi_WorkerSetTarget) {
                            void* tArgs[1] = { dropComp };
                            il2cpp_runtime_invoke(mi_WorkerSetTarget, workerComp, tArgs, nullptr);
                        } else {
                            void* archerComp = tArcher ? fn_GetComponent(uGO, tArcher, mi_GetComponent) : nullptr;
                            if (archerComp && mi_ArcherSetTarget) {
                                void* tArgs[1] = { dropComp };
                                il2cpp_runtime_invoke(mi_ArcherSetTarget, archerComp, tArgs, nullptr);
                            }
                        }
                    }
                }
            }
        }

        extern void InvalidateMonitorCensus();
        InvalidateMonitorCensus();

        if (dropCount > 0) {
            const char* nameStr = isShield ? "Round Shield" :
                                  (isArcher ? "Bow" :
                                  (isPike ? "Pike" :
                                  (isKatana ? "Katana" :
                                  (isFarmer ? "Scythe" :
                                  (isJavelin ? "Javelin" :
                                  (isPapyrus ? "Papyrus Scroll" : "Hammer"))))));
            LogAction("DropTool", LogType::Success, TR_RAW("TOAST_DROP_TOOL_FMT"), dropCount, nameStr);
            return;
        }
    }

    // Direct fallback if prefab not found:
    // For Shields: equip all unshielded citizens (Archers, Builders, Farmers, Peasants) with round shields directly (Norse Lands)
    if (isShield) {
        void* cNpcShieldUser = FindClass("Assembly-CSharp", "", "NpcShieldUser");
        void* mi_SetShieldEnabled = cNpcShieldUser ? FindMethod(cNpcShieldUser, "SetShieldEnabled", 2) : nullptr;
        size_t off_hasShield = cNpcShieldUser ? FieldOffset(cNpcShieldUser, "hasShield") : 0;

        if (cNpcShieldUser && fn_FindAll && mi_SetShieldEnabled) {
            void* tNpcShieldUser = il2cpp_type_get_object(il2cpp_class_get_type(cNpcShieldUser));
            if (tNpcShieldUser) {
                void* arr = fn_FindAll(tNpcShieldUser, mi_FindAll);
                if (arr) {
                    unsigned un = il2cpp_array_length(arr);
                    void** uItems = (void**)((char*)arr + 0x20);
                    int directEquipCount = 0;
                    for (unsigned i = 0; i < un; i++) {
                        void* nsu = uItems[i];
                        if (!nsu || !IsUnityObjectAlive(nsu)) continue;
                        void* uGO = fn_get_gameObject ? fn_get_gameObject(nsu, mi_get_gameObject) : nullptr;
                        if (!uGO || (fn_ActiveInHier && !fn_ActiveInHier(uGO, mi_ActiveInHier))) continue;
                        if (off_hasShield && *(bool*)((char*)nsu + off_hasShield)) continue;
                        bool bTrue = true;
                        int defHp = 0;
                        void* args[2] = { &bTrue, &defHp };
                        void* exc = nullptr;
                        il2cpp_runtime_invoke(mi_SetShieldEnabled, nsu, args, &exc);
                        if (!exc) directEquipCount++;
                    }
                    if (directEquipCount > 0) {
                        extern void InvalidateMonitorCensus();
                        InvalidateMonitorCensus();
                        LogAction("DropTool", LogType::Success, TR_RAW("TOAST_DROP_TOOL_FMT"), directEquipCount, "Round Shield");
                        return;
                    }
                }
            }
        }
        LogAction("DropTool", LogType::Info, "Round Shields are only available in Norse Lands biome");
        return;
    }

    // Direct fallback if prefab not found for Papyrus: promote active Workers/Farmers directly
    if (isPapyrus && !papyrusTargets.empty()) {
        void* cChar = FindClass("Assembly-CSharp", "", "Character");
        void* mi_Promote = cChar ? FindMethod(cChar, "Promote", 2) : nullptr;
        void* cWorkerCls = FindClass("Assembly-CSharp", "", "Worker");
        void* tChar = cChar ? il2cpp_type_get_object(il2cpp_class_get_type(cChar)) : nullptr;
        int directPromoted = 0;
        if (mi_Promote && tChar && fn_GetComponent && fn_get_gameObject) {
            for (void* obj : papyrusTargets) {
                if (!obj || !IsUnityObjectAlive(obj)) continue;
                void* go = fn_get_gameObject(obj, mi_get_gameObject);
                void* ch = go ? fn_GetComponent(go, tChar, mi_GetComponent) : nullptr;
                if (!ch) continue;
                bool isW = (cWorkerCls && *(void**)obj == cWorkerCls);
                void* il2Tag = il2cpp_string_new(isW ? "WorkerPapyrus" : "FarmerPapyrus");
                void* pArgs[2] = { il2Tag, nullptr };
                void* pExc = nullptr;
                il2cpp_runtime_invoke(mi_Promote, ch, pArgs, &pExc);
                if (!pExc) directPromoted++;
            }
        }
        if (directPromoted > 0) {
            extern void InvalidateMonitorCensus();
            InvalidateMonitorCensus();
            LogAction("DropTool", LogType::Success, TR_RAW("TOAST_DROP_TOOL_FMT"), directPromoted, "Papyrus Scroll");
            return;
        }
    }

    // Direct fallback if prefab not found: promote unemployed peasants directly via O(1) UnitCacheManager
    void* cPeasant = FindClass("Assembly-CSharp", "", "Peasant");
    if (!isShield && !isPapyrus && cPeasant) {
        extern void GetActivePeasants(std::vector<void*>& outPeasants);
        std::vector<void*> activePeasants;
        GetActivePeasants(activePeasants);
        if (!activePeasants.empty()) {
            void* cChar = FindClass("Assembly-CSharp", "", "Character");
            void* mi_Promote = cChar ? FindMethod(cChar, "Promote", 2) : nullptr;
            size_t off_char = FieldOffset(cPeasant, "_character");
            int directEquipped = 0;
            const char* promoteTag = isArcher ? "Archer" :
                                     (isPike ? "Pikeman" :
                                     (isKatana ? "Ninja" :
                                     (isFarmer ? "Farmer" :
                                     (isJavelin ? "JavelinThrower" : "Worker"))));
            for (void* pObj : activePeasants) {
                if (!pObj) continue;
                void* ch = off_char ? *(void**)((char*)pObj + off_char) : nullptr;
                if (!ch && fn_GetComponent && fn_get_gameObject) {
                    void* go = fn_get_gameObject(pObj, mi_get_gameObject);
                    if (go) ch = fn_GetComponent(go, il2cpp_type_get_object(il2cpp_class_get_type(cChar)), mi_GetComponent);
                }
                if (ch && mi_Promote) {
                    void* il2Tag = il2cpp_string_new(promoteTag);
                    void* args[2] = { il2Tag, nullptr };
                    void* exc = nullptr;
                    il2cpp_runtime_invoke(mi_Promote, ch, args, &exc);
                    if (!exc) directEquipped++;
                }
            }
            if (directEquipped > 0) {
                extern void InvalidateMonitorCensus();
                InvalidateMonitorCensus();
                LogAction("DropTool", LogType::Success, TR_RAW("TOAST_DROP_TOOL_FMT"), directEquipped, promoteTag);
                return;
            }
        }
    }

    LogAction("DropTool", LogType::Error, "Failed: Tool prefab '%s' not found", toolName);
}

void DropTool(const char* toolType) {
    char buf[32] = {};
    strncpy(buf, toolType, 31);
    std::string s(buf);
    QueueAction([s]() { DoDropTool(s.c_str()); });
}

void DropShield() {
    QueueAction([]() { DoDropTool("Shield"); });
}

// ── Catapult Boulder Launch ─────────────────────────────────────────────────
static void* FindBoulderPrefab() {
    if (s_cachedBoulderPrefab && IsUnityObjectAlive(s_cachedBoulderPrefab)) return s_cachedBoulderPrefab;
    s_cachedBoulderPrefab = nullptr;

    // 1. Check Catapult instances in scene
    if (g_typeCatapult && fn_FindAll && off_catapultBoulderPrefab) {
        void* cArr = fn_FindAll(g_typeCatapult, mi_FindAll);
        if (cArr) {
            unsigned n = il2cpp_array_length(cArr);
            void** items = (void**)((char*)cArr + 0x20);
            for (unsigned i = 0; i < n; i++) {
                if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                void* prefab = *(void**)((char*)items[i] + off_catapultBoulderPrefab);
                if (prefab && IsUnityObjectAlive(prefab)) {
                    s_cachedBoulderPrefab = prefab;
                    return prefab;
                }
                if (off_catapultBoulderData) {
                    void* bd = *(void**)((char*)items[i] + off_catapultBoulderData);
                    if (bd && IsUnityObjectAlive(bd) && off_bdBoulder) {
                        void* p = *(void**)((char*)bd + off_bdBoulder);
                        if (p && IsUnityObjectAlive(p)) {
                            s_cachedBoulderPrefab = p;
                            return p;
                        }
                    }
                }
            }
        }
    }

    // 2. Check BoulderData ScriptableObjects
    if (g_typeBoulderData && fn_FindAll && off_bdBoulder) {
        void* bdArr = fn_FindAll(g_typeBoulderData, mi_FindAll);
        if (bdArr) {
            unsigned n = il2cpp_array_length(bdArr);
            void** items = (void**)((char*)bdArr + 0x20);
            for (unsigned i = 0; i < n; i++) {
                if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                void* prefab = *(void**)((char*)items[i] + off_bdBoulder);
                if (prefab && IsUnityObjectAlive(prefab)) {
                    s_cachedBoulderPrefab = prefab;
                    return prefab;
                }
            }
        }
    }

    // 3. Fallback: Resources.FindObjectsOfTypeAll for Boulder or Launchable
    void* cBoulder = FindClass("Assembly-CSharp", "", "Boulder");
    if (!cBoulder) cBoulder = FindClass("Assembly-CSharp", "", "Launchable");
    void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
    if (cRes && cBoulder) {
        void* mi_FindAllAll = FindMethod(cRes, "FindObjectsOfTypeAll", 1);
        if (mi_FindAllAll) {
            void* tB = il2cpp_type_get_object(il2cpp_class_get_type(cBoulder));
            void* args[1] = { tB };
            void* exc = nullptr;
            void* resArr = il2cpp_runtime_invoke(mi_FindAllAll, nullptr, args, &exc);
            if (resArr && !exc) {
                unsigned n = il2cpp_array_length(resArr);
                void** items = (void**)((char*)resArr + 0x20);
                for (unsigned i = 0; i < n; i++) {
                    if (!items[i]) continue;
                    if (fn_get_gameObject) {
                        void* go = fn_get_gameObject(items[i], mi_get_gameObject);
                        if (go) {
                            s_cachedBoulderPrefab = go;
                            return go;
                        }
                    }
                    s_cachedBoulderPrefab = items[i];
                    return items[i];
                }
            }
        }
    }
    return nullptr;
}

static int GetPlayerFacingDirection() {
    // 1. Direct active key input
    if ((GetAsyncKeyState('A') & 0x8000) || (GetAsyncKeyState(VK_LEFT) & 0x8000)) {
        s_lastPlayerDirection = -1;
        return -1;
    }
    if ((GetAsyncKeyState('D') & 0x8000) || (GetAsyncKeyState(VK_RIGHT) & 0x8000)) {
        s_lastPlayerDirection = 1;
        return 1;
    }

    // 2. Check player or steed transform rotation / localScale
    if (g_currentPlayer && fn_get_transform) {
        static void* cTransform = nullptr;
        static void* mi_getLocalScale = nullptr;
        static void* mi_getEulerAngles = nullptr;
        static bool s_trInit = false;
        if (!s_trInit) {
            cTransform = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
            if (cTransform) {
                mi_getLocalScale = FindMethod(cTransform, "get_localScale", 0);
                mi_getEulerAngles = FindMethod(cTransform, "get_localEulerAngles", 0);
            }
            s_trInit = true;
        }

        void* tr = fn_get_transform(g_currentPlayer, mi_get_transform);
        if (tr) {
            if (mi_getLocalScale) {
                typedef Vector3 (*t_GetVec3)(void*, const void*);
                Vector3 sc = ((t_GetVec3)MethodPtr(mi_getLocalScale))(tr, mi_getLocalScale);
                if (sc.x < -0.01f) {
                    s_lastPlayerDirection = -1;
                    return -1;
                }
            }
            if (mi_getEulerAngles) {
                typedef Vector3 (*t_GetVec3)(void*, const void*);
                Vector3 rot = ((t_GetVec3)MethodPtr(mi_getEulerAngles))(tr, mi_getEulerAngles);
                if (rot.y > 80.0f && rot.y < 280.0f) {
                    s_lastPlayerDirection = -1;
                    return -1;
                } else if (rot.y < 45.0f || rot.y > 315.0f) {
                    s_lastPlayerDirection = 1;
                    return 1;
                }
            }
        }

        if (off_playerSteed) {
            void* steed = *(void**)((char*)g_currentPlayer + off_playerSteed);
            if (steed) {
                void* steedTr = fn_get_transform(steed, mi_get_transform);
                if (steedTr && mi_getEulerAngles) {
                    typedef Vector3 (*t_GetVec3)(void*, const void*);
                    Vector3 rot = ((t_GetVec3)MethodPtr(mi_getEulerAngles))(steedTr, mi_getEulerAngles);
                    if (rot.y > 80.0f && rot.y < 280.0f) {
                        s_lastPlayerDirection = -1;
                        return -1;
                    } else if (rot.y < 45.0f || rot.y > 315.0f) {
                        s_lastPlayerDirection = 1;
                        return 1;
                    }
                }
            }
        }
    }

    // 3. Fallback to cached mover direction
    return s_lastPlayerDirection != 0 ? s_lastPlayerDirection : 1;
}

static void DoLaunchBoulder() {
    EnsureAttached();
    void* player = GetCurrentPlayer();
    if (!IsGamePlaying() || !player || !IsUnityObjectAlive(player)) {
        LogAction("Catapult", LogType::Error, "Cannot launch boulder: Game not playing or player null");
        return;
    }
    if (!fn_get_transform || !fn_get_position || !fn_SpawnGO || !fn_Launch) {
        LogAction("Catapult", LogType::Error, "Cannot launch boulder: Engine methods not found");
        return;
    }

    void* tr = fn_get_transform(player, mi_get_transform);
    if (!tr || !IsUnityObjectAlive(tr)) {
        LogAction("Catapult", LogType::Error, "Cannot launch boulder: Player transform unavailable");
        return;
    }
    Vector3 pos = fn_get_position(tr, mi_get_position);

    float facing = (float)GetPlayerFacingDirection();

    pos.x += facing * 2.2f;
    pos.y += 0.8f; // Waist height so it flies cleanly forward

    void* prefab = FindBoulderPrefab();
    if (!prefab) {
        LogAction("Catapult", LogType::Error, "Boulder prefab not found");
        return;
    }

    void* spawned = fn_SpawnGO(prefab, pos, Quaternion{ 0, 0, 0, 1 }, nullptr, true, true, false, mi_SpawnGO);
    if (!spawned || !IsUnityObjectAlive(spawned)) spawned = fn_SpawnGO(prefab, pos, Quaternion{ 0, 0, 0, 1 }, nullptr, false, false, true, mi_SpawnGO);
    if (!spawned || !IsUnityObjectAlive(spawned)) {
        // Cached prefab may have gone stale across island transition; clear cache and retry once
        s_cachedBoulderPrefab = nullptr;
        prefab = FindBoulderPrefab();
        if (prefab) {
            spawned = fn_SpawnGO(prefab, pos, Quaternion{ 0, 0, 0, 1 }, nullptr, true, true, false, mi_SpawnGO);
            if (!spawned || !IsUnityObjectAlive(spawned)) spawned = fn_SpawnGO(prefab, pos, Quaternion{ 0, 0, 0, 1 }, nullptr, false, false, true, mi_SpawnGO);
        }
    }
    if (!spawned || !IsUnityObjectAlive(spawned)) {
        LogAction("Catapult", LogType::Error, "Failed to spawn boulder GameObject");
        return;
    }

    void* launchable = spawned;
    if (g_typeLaunchable && fn_GetComponent) {
        void* c = fn_GetComponent(spawned, g_typeLaunchable, mi_GetComponent);
        if (c) launchable = c;
    }

    if (launchable) {
        // Ensure boulder damages enemies, not citizens
        if (off_launchedByEnemies) {
            *(bool*)((char*)launchable + off_launchedByEnemies) = false;
        }

        // Parabolic arc gravity scale
        static void* s_miSetGravScale = nullptr;
        static bool s_gravInited = false;
        if (!s_gravInited) {
            void* cRB2D = FindClass("UnityEngine.Physics2DModule", "UnityEngine", "Rigidbody2D");
            if (cRB2D) s_miSetGravScale = FindMethod(cRB2D, "set_gravityScale", 1);
            s_gravInited = true;
        }
        if (fn_GetRigidbody && s_miSetGravScale) {
            void* rb = fn_GetRigidbody(launchable, mi_GetRigidbody);
            if (rb) {
                float gScale = 0.05f;
                void* args[1] = { &gScale };
                void* exc = nullptr;
                il2cpp_runtime_invoke(s_miSetGravScale, rb, args, &exc);
            }
        }

        void* playerGO = fn_get_gameObject ? fn_get_gameObject(player, mi_get_gameObject) : nullptr;
        float flightSpeed = (g_config.spaceBoulderSpeed >= 5.0f && g_config.spaceBoulderSpeed <= 100.0f) ? g_config.spaceBoulderSpeed : 16.0f;
        float lift = 0.0f; // Laser-straight horizontal flight instead of going up
        Vector2 force = { facing * flightSpeed, lift };
        fn_Launch(launchable, force, playerGO, mi_Launch);

        LogAction("BoulderCheat", LogType::Success, "Fired straight boulder forward (%s, speed=%.1f)", facing > 0 ? "Right" : "Left", flightSpeed);
    }
}

void LaunchBoulder() {
    QueueAction([]() { DoLaunchBoulder(); });
}

// ── Builder Buffs & Instant Construction ────────────────────────────────────
static void* g_typeWorker = nullptr;
static size_t off_workerRunSpeed = 0;
static float s_baseRunSpeed = 0.0f;
static bool s_buildersBuffed = false;
static bool s_builderInited = false;
static void* s_mi_mgr_get_Inst_w = nullptr;
static void* s_mi_mgr_get_kingdom_w = nullptr;
static void* s_mi_worker_isStationary = nullptr;
static void* s_mi_tr_get_parent = nullptr;
static void* s_mi_obj_get_name = nullptr;
static size_t s_off_mgr_kingdom_w = 0;
static size_t s_off_k_workers = 0;

void UpdateBuilderBuffs() {
    EnsureAttached();

    if (!s_builderInited) {
        void* cWorker = FindClass("Assembly-CSharp", "", "Worker");
        if (cWorker) {
            g_typeWorker = il2cpp_type_get_object(il2cpp_class_get_type(cWorker));
            off_workerRunSpeed = FieldOffset(cWorker, "runSpeed");
            off_workerWorkTime = FieldOffset(cWorker, "workTime");
            off_workerCurrentWork = FieldOffset(cWorker, "_currentWork");
            if (!off_workerCurrentWork) off_workerCurrentWork = FieldOffset(cWorker, "currentWork");
            s_mi_worker_isStationary = FindMethod(cWorker, "IsStationary", 0);
        }
        void* cTr = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
        if (cTr) {
            s_mi_tr_get_parent = FindMethod(cTr, "get_parent", 0);
        }
        void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
        if (cObj) {
            s_mi_obj_get_name = FindMethod(cObj, "get_name", 0);
        }
        void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
        if (cMgr) {
            s_mi_mgr_get_Inst_w = FindMethod(cMgr, "get_Inst", 0);
            s_mi_mgr_get_kingdom_w = FindMethod(cMgr, "get_kingdom", 0);
            s_off_mgr_kingdom_w = FieldOffset(cMgr, "kingdom");
            if (!s_off_mgr_kingdom_w) s_off_mgr_kingdom_w = FieldOffset(cMgr, "_kingdom");
            if (!s_off_mgr_kingdom_w) s_off_mgr_kingdom_w = FieldOffset(cMgr, "<kingdom>k__BackingField");
        }
        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        if (cKingdom) {
            s_off_k_workers = FieldOffset(cKingdom, "_workers");
            if (!s_off_k_workers) s_off_k_workers = FieldOffset(cKingdom, "workers");
        }
        s_builderInited = true;
    }

    bool wantsBuff = (g_config.hyperBuilders || g_config.builderSpeedMult != 1.0f || g_config.builderEfficiency != 1.0f);

    static bool  s_lastAppliedHyper = false;
    static float s_lastAppliedSpeedMult = 1.0f;
    static float s_lastAppliedEfficiency = 1.0f;
    bool configChanged = (g_config.hyperBuilders != s_lastAppliedHyper) ||
                         (std::abs(g_config.builderSpeedMult - s_lastAppliedSpeedMult) > 0.001f) ||
                         (std::abs(g_config.builderEfficiency - s_lastAppliedEfficiency) > 0.001f);

    // If buffs are turned off and workers were already restored, skip scanning
    if (!wantsBuff && !s_buildersBuffed && !configChanged) {
        return;
    }

    // Throttle maintenance scans when already buffed to every 15000ms (slider/toggle changes still apply immediately)
    static DWORD s_lastWorkerScanTick = 0;
    DWORD now = GetTickCount();
    if (!configChanged && wantsBuff && s_buildersBuffed && (now - s_lastWorkerScanTick < 15000)) {
        return;
    }
    s_lastWorkerScanTick = now;
    s_lastAppliedHyper = g_config.hyperBuilders;
    s_lastAppliedSpeedMult = g_config.builderSpeedMult;
    s_lastAppliedEfficiency = g_config.builderEfficiency;
    if (!off_workerRunSpeed && !off_workerWorkTime) return;

    std::vector<void*> activeSiegeWeapons;
    extern void GetActiveSiegeWeapons(std::vector<void*>& outWeapons);
    GetActiveSiegeWeapons(activeSiegeWeapons);

    // Precompute siege weapon positions ONCE outside the worker loop (O(W+S) instead of O(W*S) IL2CPP calls!)
    std::vector<Vector3> siegePositions;
    if (!activeSiegeWeapons.empty() && fn_get_transform && fn_get_position) {
        siegePositions.reserve(activeSiegeWeapons.size());
        for (void* siegeObj : activeSiegeWeapons) {
            if (!siegeObj || !IsUnityObjectAlive(siegeObj)) continue;
            void* sTr = fn_get_transform(siegeObj, mi_get_transform);
            if (IsUnityObjectAlive(sTr)) {
                siegePositions.push_back(fn_get_position(sTr, mi_get_position));
            }
        }
    }

    // Cache siege class pointers once (eliminates leaking il2cpp_type_get_name per worker!)
    static void* s_cBallistaW = nullptr;
    static void* s_cCatapultW = nullptr;
    static void* s_cFireTowerW = nullptr;
    static void* s_cOilW = nullptr;
    static bool  s_siegeWInited = false;
    if (!s_siegeWInited) {
        s_cBallistaW  = FindClass("Assembly-CSharp", "", "Ballista");
        s_cCatapultW  = FindClass("Assembly-CSharp", "", "Catapult");
        s_cFireTowerW = FindClass("Assembly-CSharp", "", "FireTower");
        s_cOilW       = FindClass("Assembly-CSharp", "", "OilBarrel");
        s_siegeWInited = true;
    }

    auto ApplyToWorker = [&](void* worker) {
        if (!worker || !IsUnityObjectAlive(worker)) return;
        void* go = fn_get_gameObject ? fn_get_gameObject(worker, mi_get_gameObject) : nullptr;
        if (!go || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) return;

        bool isOperatingSiege = false;

        // 1. Current assigned work check (O(1) class pointer compare, zero allocations)
        if (off_workerCurrentWork) {
            void* currentWork = *(void**)((char*)worker + off_workerCurrentWork);
            if (currentWork && IsUnityObjectAlive(currentWork)) {
                void* workKlass = *(void**)currentWork;
                if (workKlass && (workKlass == s_cBallistaW || workKlass == s_cCatapultW || workKlass == s_cFireTowerW || workKlass == s_cOilW)) {
                    isOperatingSiege = true;
                }
            }
        }

        // 2. Stationary state check (manning a defensive station)
        if (!isOperatingSiege && s_mi_worker_isStationary) {
            typedef bool (*t_isStat)(void*, const void*);
            if (((t_isStat)MethodPtr(s_mi_worker_isStationary))(worker, s_mi_worker_isStationary)) {
                isOperatingSiege = true;
            }
        }

        // 3. Proximity distance check (< 8.0 meters to precomputed siege positions)
        if (!isOperatingSiege && !siegePositions.empty() && fn_get_transform && fn_get_position) {
            void* tr = fn_get_transform(worker, mi_get_transform);
            if (IsUnityObjectAlive(tr)) {
                Vector3 wPos = fn_get_position(tr, mi_get_position);
                for (const Vector3& sPos : siegePositions) {
                    float dx = wPos.x - sPos.x;
                    float dy = wPos.y - sPos.y;
                    if (dx * dx + dy * dy < 64.0f) { // 8.0 meters
                        isOperatingSiege = true;
                        break;
                    }
                }
            }
        }

        // Capture safe vanilla baselines
        if (off_workerRunSpeed) {
            float cur = *(float*)((char*)worker + off_workerRunSpeed);
            if (cur >= 1.0f && cur <= 5.0f && (s_baseRunSpeed < 1.0f || s_baseRunSpeed > 5.0f)) {
                s_baseRunSpeed = cur;
            }
            if (s_baseRunSpeed < 1.0f || s_baseRunSpeed > 5.0f) s_baseRunSpeed = 3.5f;
        }
        if (off_workerWorkTime) {
            float cur = *(float*)((char*)worker + off_workerWorkTime);
            if (cur >= 0.5f && cur <= 5.0f && (s_baseWorkTime < 0.5f || s_baseWorkTime > 5.0f)) {
                s_baseWorkTime = cur;
            }
            if (s_baseWorkTime < 0.5f || s_baseWorkTime > 5.0f) s_baseWorkTime = 1.0f;
        }

        // Apply speeds
        if (isOperatingSiege) {
            // Keep siege/tower climbers strictly at vanilla speed so they don't overshoot ladder platforms and fall off!
            if (off_workerRunSpeed) *(float*)((char*)worker + off_workerRunSpeed) = s_baseRunSpeed;
            if (off_workerWorkTime) *(float*)((char*)worker + off_workerWorkTime) = s_baseWorkTime;
        } else if (wantsBuff) {
            if (off_workerRunSpeed) {
                float mult = g_config.builderSpeedMult;
                if (g_config.hyperBuilders && mult < 3.0f) mult = 3.0f;
                *(float*)((char*)worker + off_workerRunSpeed) = s_baseRunSpeed * mult;
            }
            if (off_workerWorkTime) {
                if (g_config.hyperBuilders) {
                    *(float*)((char*)worker + off_workerWorkTime) = 0.05f;
                } else {
                    float buildSpeed = (g_config.builderEfficiency >= 0.1f) ? g_config.builderEfficiency : 1.0f;
                    *(float*)((char*)worker + off_workerWorkTime) = s_baseWorkTime / buildSpeed;
                }
            }
        } else {
            if (off_workerRunSpeed) *(float*)((char*)worker + off_workerRunSpeed) = s_baseRunSpeed;
            if (off_workerWorkTime) *(float*)((char*)worker + off_workerWorkTime) = s_baseWorkTime;
        }
    };

    // Fast path: Read Kingdom._workers HashSet<Worker> directly in O(1) without scene scan or GC allocation!
    bool usedFastList = false;
    if (s_mi_mgr_get_Inst_w && s_off_k_workers) {
        typedef void* (*t_get_Inst)(const void*);
        void* mgr = ((t_get_Inst)MethodPtr(s_mi_mgr_get_Inst_w))(s_mi_mgr_get_Inst_w);
        if (mgr && IsUnityObjectAlive(mgr)) {
            void* kingdom = nullptr;
            if (s_mi_mgr_get_kingdom_w) {
                typedef void* (*t_get_k)(void*, const void*);
                kingdom = ((t_get_k)MethodPtr(s_mi_mgr_get_kingdom_w))(mgr, s_mi_mgr_get_kingdom_w);
            }
            if (!kingdom && s_off_mgr_kingdom_w) {
                kingdom = *(void**)((char*)mgr + s_off_mgr_kingdom_w);
            }
            if (kingdom && IsUnityObjectAlive(kingdom)) {
                void* hs = *(void**)((char*)kingdom + s_off_k_workers);
                if (hs) {
                    void* hsKlass = *(void**)hs;
                    static size_t s_off_hsSlots = 0;
                    static size_t s_off_hsLastIndex = 0;
                    static size_t s_off_hsCount = 0;
                    static bool s_hsOffsetsInited = false;
                    if (!s_hsOffsetsInited && hsKlass) {
                        s_off_hsSlots = FieldOffset(hsKlass, "_slots");
                        s_off_hsLastIndex = FieldOffset(hsKlass, "_lastIndex");
                        s_off_hsCount = FieldOffset(hsKlass, "_count");
                        s_hsOffsetsInited = true;
                    }
                    if (s_off_hsSlots) {
                        void* slotsArr = *(void**)((char*)hs + s_off_hsSlots);
                        int count = s_off_hsCount ? *(int*)((char*)hs + s_off_hsCount) : 0;
                        int lastIndex = s_off_hsLastIndex ? *(int*)((char*)hs + s_off_hsLastIndex) : 0;
                        if (slotsArr && count >= 0 && lastIndex >= 0) {
                            if (count > 0 && lastIndex > 0) {
                                size_t maxLen = *(size_t*)((char*)slotsArr + 0x18);
                                if (lastIndex > (int)maxLen) lastIndex = (int)maxLen;
                                char* slotBase = (char*)slotsArr + 0x20;
                                for (int i = 0; i < lastIndex; i++) {
                                    char* slot = slotBase + (i * 16);
                                    int hashCode = *(int*)(slot + 0);
                                    if (hashCode < 0) continue; // Unoccupied or deleted slot
                                    void* worker = *(void**)(slot + 8);
                                    ApplyToWorker(worker);
                                }
                            }
                            usedFastList = true;
                        }
                    }
                }
            }
        }
    }

    if (!usedFastList && g_typeWorker && fn_FindAll) {
        void* arr = fn_FindAll(g_typeWorker, mi_FindAll);
        if (arr) {
            unsigned n = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < n; i++) {
                ApplyToWorker(items[i]);
            }
        }
    }

    s_buildersBuffed = wantsBuff;
}

void UpdateInstantBuild() {
    if (!IsGamePlaying()) return;

    static void* cCBC = nullptr;
    static void* mi_set_AllAutoBuild = nullptr;
    static void* mi_ForceComplete = nullptr;
    static void* mi_get_NeedsMoreWork = nullptr;
    static size_t off_cbcBuildPoints = 0;
    static size_t off_cbcCurBuildPoints = 0;
    static void* tCBC = nullptr;
    static void* cWB = nullptr;
    static void* mi_CompleteConstruction = nullptr;
    static void* mi_get_UnderConstruction = nullptr;
    static void* tWB = nullptr;
    static bool s_inited = false;
    static bool s_lastState = false;
    static DWORD s_lastScanTick = 0;

    if (!s_inited) {
        cCBC = FindClass("Assembly-CSharp", "", "ConstructionBuildingComponent");
        if (cCBC) {
            mi_set_AllAutoBuild = FindMethod(cCBC, "set_AllAutoBuild", 1);
            mi_ForceComplete = FindMethod(cCBC, "ForceComplete", 0);
            mi_get_NeedsMoreWork = FindMethod(cCBC, "get_NeedsMoreWork", 0);
            off_cbcBuildPoints = FieldOffset(cCBC, "_buildPoints");
            off_cbcCurBuildPoints = FieldOffset(cCBC, "_currentBuildPoints");
            tCBC = il2cpp_type_get_object(il2cpp_class_get_type(cCBC));
        }
        cWB = FindClass("Assembly-CSharp", "", "WorkableBuilding");
        if (cWB) {
            mi_CompleteConstruction = FindMethod(cWB, "CompleteConstruction", 0);
            mi_get_UnderConstruction = FindMethod(cWB, "get_UnderConstruction", 0);
            tWB = il2cpp_type_get_object(il2cpp_class_get_type(cWB));
        }
        s_inited = true;
    }

    if (!g_config.instantBuild) {
        if (s_lastState) {
            if (mi_set_AllAutoBuild) {
                bool autoBuild = false;
                void* args[1] = { &autoBuild };
                il2cpp_runtime_invoke(mi_set_AllAutoBuild, nullptr, args, nullptr);
            }
            s_lastState = false;
            s_lastScanTick = 0;
        }
        return;
    }

    DWORD now = GetTickCount();
    bool justEnabled = !s_lastState;
    if (justEnabled || (now - s_lastScanTick >= 5000)) {
        if (mi_set_AllAutoBuild) {
            bool autoBuild = true;
            void* args[1] = { &autoBuild };
            il2cpp_runtime_invoke(mi_set_AllAutoBuild, nullptr, args, nullptr);
        }
    }
    s_lastState = true;

    if (!fn_FindAll) return;
    if (!justEnabled && (now - s_lastScanTick < 1500)) {
        return;
    }
    s_lastScanTick = now;

    // 0. Scan active Scaffolding instances first (catches constructions already started BEFORE Instant Build was enabled!)
    static void* tScaff = nullptr;
    static void* mi_ScaffGetBuilding = nullptr;
    static void* mi_ScaffCompleteRemove = nullptr;
    static bool s_scaffInit = false;
    if (!s_scaffInit) {
        void* cScaff = FindClass("Assembly-CSharp", "", "Scaffolding");
        if (cScaff) {
            tScaff = il2cpp_type_get_object(il2cpp_class_get_type(cScaff));
            mi_ScaffGetBuilding = FindMethod(cScaff, "get_Building", 0);
            mi_ScaffCompleteRemove = FindMethod(cScaff, "CompleteAndRemove", 0);
        }
        s_scaffInit = true;
    }
    if (tScaff && fn_GetComponent) {
        void* arr = fn_FindAll(tScaff, mi_FindAll);
        if (arr) {
            unsigned n = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < n; ++i) {
                void* scaff = items[i];
                if (!scaff || !IsUnityObjectAlive(scaff)) continue;
                void* bGo = nullptr;
                if (mi_ScaffGetBuilding) {
                    void* exc = nullptr;
                    bGo = il2cpp_runtime_invoke(mi_ScaffGetBuilding, scaff, nullptr, &exc);
                    if (exc) bGo = nullptr;
                }
                bool completed = false;
                if (bGo && IsUnityObjectAlive(bGo)) {
                    if (tCBC && mi_ForceComplete) {
                        void* cbc = fn_GetComponent(bGo, tCBC, mi_GetComponent);
                        if (cbc && IsUnityObjectAlive(cbc)) {
                            void* exc = nullptr;
                            il2cpp_runtime_invoke(mi_ForceComplete, cbc, nullptr, &exc);
                            if (!exc) completed = true;
                        }
                    }
                    if (!completed && tWB && mi_CompleteConstruction) {
                        void* wb = fn_GetComponent(bGo, tWB, mi_GetComponent);
                        if (wb && IsUnityObjectAlive(wb)) {
                            void* exc = nullptr;
                            il2cpp_runtime_invoke(mi_CompleteConstruction, wb, nullptr, &exc);
                            if (!exc) completed = true;
                        }
                    }
                }
                if (!completed && mi_ScaffCompleteRemove) {
                    void* exc = nullptr;
                    il2cpp_runtime_invoke(mi_ScaffCompleteRemove, scaff, nullptr, &exc);
                }
            }
        }
    }

    // 1. Scan WorkableBuilding instances currently under construction
    if (tWB && mi_CompleteConstruction && mi_get_UnderConstruction) {
        void* arr = fn_FindAll(tWB, mi_FindAll);
        if (arr) {
            unsigned n = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < n; ++i) {
                void* wb = items[i];
                if (!wb || !IsUnityObjectAlive(wb)) continue;
                void* exc = nullptr;
                void* res = il2cpp_runtime_invoke(mi_get_UnderConstruction, wb, nullptr, &exc);
                bool underConst = (!exc && res && *(bool*)il2cpp_object_unbox(res));
                if (underConst) {
                    void* exc2 = nullptr;
                    il2cpp_runtime_invoke(mi_CompleteConstruction, wb, nullptr, &exc2);
                }
            }
        }
    }

    // 2. Scan ConstructionBuildingComponent instances - ONLY force complete if actively needing work!
    if (tCBC && mi_ForceComplete) {
        void* arr = fn_FindAll(tCBC, mi_FindAll);
        if (arr) {
            unsigned n = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < n; ++i) {
                void* cbc = items[i];
                if (!cbc || !IsUnityObjectAlive(cbc)) continue;

                bool needsWork = false;
                if (mi_get_NeedsMoreWork) {
                    void* exc = nullptr;
                    void* res = il2cpp_runtime_invoke(mi_get_NeedsMoreWork, cbc, nullptr, &exc);
                    needsWork = (!exc && res && *(bool*)il2cpp_object_unbox(res));
                } else if (off_cbcBuildPoints && off_cbcCurBuildPoints) {
                    int totalPts = *(int*)((char*)cbc + off_cbcBuildPoints);
                    float curPts = *(float*)((char*)cbc + off_cbcCurBuildPoints);
                    needsWork = (totalPts > 0 && curPts < (float)totalPts);
                }
                if (!needsWork) continue;

                void* exc = nullptr;
                il2cpp_runtime_invoke(mi_ForceComplete, cbc, nullptr, &exc);
            }
        }
    }
}

// -------------------------------------------------------------------------
// Special Weapons Unlocker (Divine Artifacts & Powers)
// -------------------------------------------------------------------------
static void* s_classItemAbility = nullptr;
static void* s_typeItemAbility = nullptr;
static void* s_miSetItem = nullptr;
static void* s_miGetCurrentItemType = nullptr;
static bool  s_weaponApiInited = false;

static void EnsureSpecialWeaponApi() {
    if (s_weaponApiInited) return;
    s_classItemAbility = FindClass("Assembly-CSharp", "Rulers", "ItemBasedRulerAbility");
    if (s_classItemAbility) {
        s_typeItemAbility = il2cpp_type_get_object(il2cpp_class_get_type(s_classItemAbility));
        s_miSetItem = FindMethod(s_classItemAbility, "SetItem", 1);
        s_miGetCurrentItemType = FindMethod(s_classItemAbility, "get_CurrentItemType", 0);
    }
    s_weaponApiInited = true;
}

static void* GetPlayerRulerAbility(void* player) {
    EnsureSpecialWeaponApi();
    if (!s_typeItemAbility || !player) return nullptr;

    void* cComp = FindClass("UnityEngine.CoreModule", "UnityEngine", "Component");
    void* mi_GCIC = cComp ? FindMethod(cComp, "GetComponentInChildren", 2) : nullptr;
    void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
    size_t off_activeRider = cPlayer ? FieldOffset(cPlayer, "_activeRider") : 0;
    void* rider = off_activeRider ? *(void**)((char*)player + off_activeRider) : nullptr;

    // 1. Check on _activeRider FIRST so we always get the currently active monarch model's ItemBasedRulerAbility
    //    instead of an inactive skin/model child under Player!
    if (rider && mi_GCIC) {
        bool includeInactive = false;
        void* args[2] = { s_typeItemAbility, &includeInactive };
        void* comp = il2cpp_runtime_invoke(mi_GCIC, rider, args, nullptr);
        if (comp) return comp;

        includeInactive = true;
        comp = il2cpp_runtime_invoke(mi_GCIC, rider, args, nullptr);
        if (comp) return comp;
    }

    // 2. Check directly on Player GameObject
    void* playerGo = fn_get_gameObject ? fn_get_gameObject(player, mi_get_gameObject) : nullptr;
    if (playerGo && fn_GetComponent) {
        void* comp = fn_GetComponent(playerGo, s_typeItemAbility, mi_GetComponent);
        if (comp) return comp;
    }

    // 3. Fallback: search active children of Player first, then inactive
    if (mi_GCIC) {
        bool includeInactive = false;
        void* args[2] = { s_typeItemAbility, &includeInactive };
        void* comp = il2cpp_runtime_invoke(mi_GCIC, player, args, nullptr);
        if (comp) return comp;

        includeInactive = true;
        comp = il2cpp_runtime_invoke(mi_GCIC, player, args, nullptr);
        if (comp) return comp;
    }

    return nullptr;
}

static const char* GetWeaponEnglishName(int weaponType) {
    switch (weaponType) {
        case 0: return "None (Unequip)";
        case 1: return "Thor's Hammer (Mjolnir)";
        case 2: return "Scythe of Hel";
        case 3: return "Heimdall's Horn";
        case 4: return "Staff of Loki";
        case 5: return "Hammer of Hephaestus";
        case 6: return "Staff of Hermes";
        case 7: return "Bow of Artemis";
        case 8: return "Medusa's Aegis";
        case 9: return "Staff of Ra";
        case 10: return "Book of the Dead";
        case 11: return "Flail of Anubis";
        case 12: return "Scepter of Khonsu";
        default: return "Divine Weapon";
    }
}

static void* FindWeaponPrefab(int itemType) {
    if (itemType <= 0 || itemType > 12) return nullptr;
    if (s_cachedWeaponPrefabs[itemType]) return s_cachedWeaponPrefabs[itemType];

    void* cHolder = FindClass("Assembly-CSharp", "", "BiomeHolder");
    void* holder = nullptr;
    if (cHolder) {
        void* fInst = il2cpp_class_get_field_from_name ? il2cpp_class_get_field_from_name(cHolder, "inst") : nullptr;
        if (fInst && il2cpp_field_static_get_value) {
            il2cpp_field_static_get_value(fInst, &holder);
        }
        if (!holder) {
            void* mi_getInst = FindMethod(cHolder, "get_Inst", 0);
            if (mi_getInst) {
                void* exc = nullptr;
                holder = il2cpp_runtime_invoke(mi_getInst, nullptr, nullptr, &exc);
            }
        }
    }

    void* cAssets = FindClass("Assembly-CSharp", "", "BiomeSpecificAssets");
    void* mi_GetItemByType = cAssets ? FindMethod(cAssets, "GetItemOfPowerByType", 1) : nullptr;
    void* cItemOfPower = FindClass("Assembly-CSharp", "", "ItemOfPower");
    size_t off_itemsOfPower = cAssets ? FieldOffset(cAssets, "itemsOfPower") : 0;
    size_t off_itemType = cItemOfPower ? FieldOffset(cItemOfPower, "itemType") : 0;

    auto CheckAssets = [&](void* bAssets) -> void* {
        if (!bAssets) return nullptr;
        // 1. Native method lookup: BiomeSpecificAssets.GetItemOfPowerByType(itemType)
        if (mi_GetItemByType) {
            void* args[1] = { &itemType };
            void* exc = nullptr;
            void* res = il2cpp_runtime_invoke(mi_GetItemByType, bAssets, args, &exc);
            if (!exc && res) return res;
        }
        // 2. Fallback to itemsOfPower list inspection
        if (off_itemsOfPower && off_itemType) {
            void* list = *(void**)((char*)bAssets + off_itemsOfPower);
            if (list) {
                void* arr = *(void**)((char*)list + 0x10);
                int size = *(int*)((char*)list + 0x18);
                if (arr && size > 0) {
                    void** items = (void**)((char*)arr + 0x20);
                    for (int i = 0; i < size; ++i) {
                        void* it = items[i];
                        if (!it) continue;
                        if (*(int*)((char*)it + off_itemType) == itemType) {
                            return it;
                        }
                    }
                }
            }
        }
        return nullptr;
    };

    // 1. Try curBiomeAssets
    if (holder) {
        size_t off_curAssets = FieldOffset(cHolder, "<curBiomeAssets>k__BackingField");
        if (!off_curAssets) off_curAssets = FieldOffset(cHolder, "curBiomeAssets");
        if (!off_curAssets) off_curAssets = FieldOffset(cHolder, "_curBiomeAssets");
        if (off_curAssets) {
            void* curAssets = *(void**)((char*)holder + off_curAssets);
            void* it = CheckAssets(curAssets);
            if (it) {
                s_cachedWeaponPrefabs[itemType] = it;
                return it;
            }
        }
    }

    // 2. Scan all biome datasets in BiomeHolder.biomeData
    if (holder) {
        size_t off_biomeData = FieldOffset(cHolder, "biomeData");
        if (!off_biomeData) off_biomeData = FieldOffset(cHolder, "_biomeData");
        if (off_biomeData) {
            void* arr = *(void**)((char*)holder + off_biomeData);
            if (arr && il2cpp_array_length) {
                uint32_t len = il2cpp_array_length(arr);
                void* cBiomeData = FindClass("Assembly-CSharp", "", "BiomeData");
                size_t off_bsAssets = cBiomeData ? FieldOffset(cBiomeData, "biomeSpecificAssets") : 0;
                if (!off_bsAssets && cBiomeData) off_bsAssets = FieldOffset(cBiomeData, "_biomeSpecificAssets");

                for (uint32_t i = 0; i < len; ++i) {
                    void* bData = ((void**)((char*)arr + 0x20))[i];
                    if (!bData) continue;
                    void* bAssets = off_bsAssets ? *(void**)((char*)bData + off_bsAssets) : nullptr;
                    void* it = CheckAssets(bAssets);
                    if (it) {
                        s_cachedWeaponPrefabs[itemType] = it;
                        return it;
                    }
                }
            }
        }
    }

    // 3. Fallback: Search all ItemOfPower instances/prefabs currently loaded in memory via Resources.FindObjectsOfTypeAll
    if (cItemOfPower) {
        void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
        void* miResFindAll = cRes ? FindMethod(cRes, "FindObjectsOfTypeAll", 1) : nullptr;
        t_FindObjectsOfTypeAll fnResFindAll = miResFindAll ? (t_FindObjectsOfTypeAll)MethodPtr(miResFindAll) : fn_FindAll;
        if (!miResFindAll) miResFindAll = mi_FindAll;

        if (fnResFindAll) {
            void* tItem = il2cpp_type_get_object(il2cpp_class_get_type(cItemOfPower));
            void* arr = fnResFindAll(tItem, miResFindAll);
            if (arr && il2cpp_array_length) {
                uint32_t len = il2cpp_array_length(arr);
                for (uint32_t i = 0; i < len; ++i) {
                    void* it = ((void**)((char*)arr + 0x20))[i];
                    if (!it) continue;
                    if (off_itemType && *(int*)((char*)it + off_itemType) == itemType) {
                        s_cachedWeaponPrefabs[itemType] = it;
                        return it;
                    }
                }
            }
        }
    }

    return nullptr;
}

int GetCurrentSpecialWeapon() {
    return s_currentWeaponType;
}

// ── Artemis Bow: Apply arrow count, range, damage from config ──────────────
void ApplyArtemisSettings(void* weaponComp) {
    if (!weaponComp) return;

    EnsureAttached();

    // In Kingdom Two Crowns, Artemis Bow is the concrete class ArtemisBow : ItemOfPower
    void* cArtemis = FindClass("Assembly-CSharp", "", "ArtemisBow");
    if (!cArtemis) cArtemis = FindClass("Assembly-CSharp", "", "BowOfArtemis");
    if (!cArtemis) return;
    if (*(void**)weaponComp != cArtemis) return;

    // Arrow count: _arrowsToFire (int)
    static size_t off_arrows = 0;
    if (!off_arrows) {
        off_arrows = FieldOffset(cArtemis, "_arrowsToFire");
        if (!off_arrows) off_arrows = FieldOffset(cArtemis, "arrowsToFire");
        if (!off_arrows) off_arrows = FieldOffset(cArtemis, "_arrowCount");
        if (!off_arrows) off_arrows = FieldOffset(cArtemis, "arrowCount");
        if (!off_arrows) off_arrows = FieldOffset(cArtemis, "_numberOfArrows");
        if (!off_arrows) off_arrows = FieldOffset(cArtemis, "numberOfArrows");
    }
    if (off_arrows && g_config.artemisArrowCount > 0) {
        *(int*)((char*)weaponComp + off_arrows) = g_config.artemisArrowCount;
    }

    // Ability Range: _abilityRange (float) and secondary _minNoTargetsShootRange (float)
    static size_t off_range = 0, off_minRange = 0;
    if (!off_range) {
        off_range = FieldOffset(cArtemis, "_abilityRange");
        if (!off_range) off_range = FieldOffset(cArtemis, "abilityRange");
        if (!off_range) off_range = FieldOffset(cArtemis, "_range");
        if (!off_range) off_range = FieldOffset(cArtemis, "range");
    }
    if (!off_minRange) {
        off_minRange = FieldOffset(cArtemis, "_minNoTargetsShootRange");
        if (!off_minRange) off_minRange = FieldOffset(cArtemis, "minNoTargetsShootRange");
    }

    static float s_baseRange = 0.0f;
    if (off_range) {
        float cur = *(float*)((char*)weaponComp + off_range);
        if (s_baseRange == 0.0f && cur > 0.5f) s_baseRange = cur;
        if (s_baseRange > 0.0f && g_config.artemisRange > 0.1f) {
            *(float*)((char*)weaponComp + off_range) = s_baseRange * g_config.artemisRange;
        }
    }
    static float s_baseMinRange = 0.0f;
    if (off_minRange) {
        float curMin = *(float*)((char*)weaponComp + off_minRange);
        if (s_baseMinRange == 0.0f && curMin > 0.5f) s_baseMinRange = curMin;
        if (s_baseMinRange > 0.0f && g_config.artemisRange > 0.1f) {
            *(float*)((char*)weaponComp + off_minRange) = s_baseMinRange * g_config.artemisRange;
        }
    }

    // Damage: _damagePerArrow is an int in ArtemisBow!
    static size_t off_dmg = 0;
    if (!off_dmg) {
        off_dmg = FieldOffset(cArtemis, "_damagePerArrow");
        if (!off_dmg) off_dmg = FieldOffset(cArtemis, "damagePerArrow");
        if (!off_dmg) off_dmg = FieldOffset(cArtemis, "_damage");
        if (!off_dmg) off_dmg = FieldOffset(cArtemis, "damage");
        if (!off_dmg) off_dmg = FieldOffset(cArtemis, "_arrowDamage");
    }
    static int s_baseDmg = 0;
    if (off_dmg) {
        int cur = *(int*)((char*)weaponComp + off_dmg);
        if (s_baseDmg == 0 && cur > 0 && cur < 100) s_baseDmg = cur;
        if (s_baseDmg == 0) s_baseDmg = 2; // vanilla Artemis Bow base damage per arrow
        if (g_config.artemisDamage > 0.1f) {
            int newDmg = (int)((float)s_baseDmg * g_config.artemisDamage + 0.5f);
            if (newDmg < 1) newDmg = 1;
            *(int*)((char*)weaponComp + off_dmg) = newDmg;
        }
    }

    // Splash damage radius: _damageRadius (float)
    static size_t off_radius = 0;
    if (!off_radius) {
        off_radius = FieldOffset(cArtemis, "_damageRadius");
        if (!off_radius) off_radius = FieldOffset(cArtemis, "damageRadius");
    }
    static float s_baseRadius = 0.0f;
    if (off_radius) {
        float curRad = *(float*)((char*)weaponComp + off_radius);
        if (s_baseRadius == 0.0f && curRad > 0.1f) s_baseRadius = curRad;
        if (s_baseRadius > 0.0f && g_config.artemisDamage > 0.1f) {
            *(float*)((char*)weaponComp + off_radius) = s_baseRadius * g_config.artemisDamage;
        }
    }
}

// ── Thor's Hammer: Apply lightning strikes, range, damage, cooldown from config ─
static size_t off_thorStrikes = 0;
static size_t off_thorRange = 0;
static size_t off_thorDmg = 0;
static size_t off_thorCooldown = 0;
static float s_baseThorRange = 0.0f;
static float s_baseThorDmg = 0.0f;
static float s_baseThorCooldown = 0.0f;
static int s_baseThorStrikes = 0;

void ApplyThorSettings(void* thorComp) {
    if (!thorComp || !IsUnityObjectAlive(thorComp)) return;

    void* cThor = FindClass("Assembly-CSharp", "", "ThorItem");
    void* cItemPower = FindClass("Assembly-CSharp", "", "ItemOfPower");
    if (!cThor || *(void**)thorComp != cThor) return;

    if (!off_thorStrikes) {
        off_thorStrikes = FieldOffset(cThor, "_numberOfLightningStrikes");
        if (!off_thorStrikes) off_thorStrikes = FieldOffset(cThor, "numberOfLightningStrikes");
    }
    if (!off_thorRange) {
        off_thorRange = FieldOffset(cThor, "_abilityRange");
        if (!off_thorRange) off_thorRange = FieldOffset(cThor, "abilityRange");
    }
    if (!off_thorDmg) {
        off_thorDmg = FieldOffset(cThor, "_lightningStrikeDamage");
        if (!off_thorDmg) off_thorDmg = FieldOffset(cThor, "lightningStrikeDamage");
    }
    if (cItemPower && !off_thorCooldown) {
        off_thorCooldown = FieldOffset(cItemPower, "_itemCooldown");
        if (!off_thorCooldown) off_thorCooldown = FieldOffset(cItemPower, "itemCooldown");
    }

    if (off_thorStrikes) {
        int curStrikes = *(int*)((char*)thorComp + off_thorStrikes);
        if (s_baseThorStrikes == 0 && curStrikes > 0) s_baseThorStrikes = curStrikes;
        if (g_config.thorStrikes > 0) {
            *(int*)((char*)thorComp + off_thorStrikes) = g_config.thorStrikes;
        }
    }

    if (off_thorRange) {
        float curRange = *(float*)((char*)thorComp + off_thorRange);
        if (s_baseThorRange == 0.0f && curRange > 0.5f) s_baseThorRange = curRange;
        if (s_baseThorRange > 0.0f && g_config.thorRange > 0.05f) {
            *(float*)((char*)thorComp + off_thorRange) = s_baseThorRange * g_config.thorRange;
        }
    }

    if (off_thorDmg) {
        float curDmg = *(float*)((char*)thorComp + off_thorDmg);
        if (s_baseThorDmg == 0.0f && curDmg > 0.1f) s_baseThorDmg = curDmg;
        if (s_baseThorDmg > 0.0f && g_config.thorDamage > 0.05f) {
            *(float*)((char*)thorComp + off_thorDmg) = s_baseThorDmg * g_config.thorDamage;
        }
    }

    if (off_thorCooldown) {
        float curCooldown = *(float*)((char*)thorComp + off_thorCooldown);
        if (s_baseThorCooldown == 0.0f && curCooldown > 0.1f) s_baseThorCooldown = curCooldown;
        if (s_baseThorCooldown > 0.0f && g_config.thorCooldown > 0.01f) {
            *(float*)((char*)thorComp + off_thorCooldown) = s_baseThorCooldown * g_config.thorCooldown;
        }
    }
}

void RefreshThorSettings() {
    QueueAction([]() {
        if (s_currentWeaponComp) {
            ApplyThorSettings(s_currentWeaponComp);
        }
        static void* s_typeThor = nullptr;
        if (!s_typeThor) {
            void* c = FindClass("Assembly-CSharp", "", "ThorItem");
            if (c) s_typeThor = il2cpp_type_get_object(il2cpp_class_get_type(c));
        }
        if (s_typeThor && fn_FindAll) {
            void* arr = fn_FindAll(s_typeThor, mi_FindAll);
            if (arr) {
                unsigned count = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < count; i++) {
                    if (items[i]) ApplyThorSettings(items[i]);
                }
            }
        }
    });
}

void ApplyRaSettings(void* raComp) {
    if (!raComp || !IsUnityObjectAlive(raComp)) return;

    static void* s_cRa = nullptr;
    static void* s_cItemPower = nullptr;
    static size_t off_raBeams = 0;
    static size_t off_raRange = 0;
    static size_t off_raDmg = 0;
    static size_t off_raCooldown = 0;
    static int   s_baseRaBeams = 0;
    static float s_baseRaRange = 0.0f;
    static int   s_baseRaDmg = 0;
    static float s_baseRaCooldown = 0.0f;

    if (!s_cRa) {
        s_cRa = FindClass("Assembly-CSharp", "", "StaffOfRa");
        s_cItemPower = FindClass("Assembly-CSharp", "", "ItemOfPower");
        if (s_cRa) {
            off_raBeams = FieldOffset(s_cRa, "_beamsToFire");
            off_raRange = FieldOffset(s_cRa, "_abilityRange");
            off_raDmg   = FieldOffset(s_cRa, "_damagePerBeam");
        }
        if (s_cItemPower) {
            off_raCooldown = FieldOffset(s_cItemPower, "_itemCooldown");
            if (!off_raCooldown) off_raCooldown = FieldOffset(s_cItemPower, "itemCooldown");
        }
    }
    if (!s_cRa || *(void**)raComp != s_cRa) return;

    if (off_raBeams) {
        int cur = *(int*)((char*)raComp + off_raBeams);
        if (s_baseRaBeams == 0 && cur > 0) s_baseRaBeams = cur;
        if (g_config.raBeams > 0) {
            *(int*)((char*)raComp + off_raBeams) = g_config.raBeams;
        }
    }
    if (off_raRange) {
        float cur = *(float*)((char*)raComp + off_raRange);
        if (s_baseRaRange == 0.0f && cur > 0.5f) s_baseRaRange = cur;
        if (s_baseRaRange > 0.0f && g_config.raRange > 0.05f) {
            *(float*)((char*)raComp + off_raRange) = s_baseRaRange * g_config.raRange;
        }
    }
    if (off_raDmg) {
        int cur = *(int*)((char*)raComp + off_raDmg);
        if (s_baseRaDmg == 0 && cur > 0) s_baseRaDmg = cur;
        if (s_baseRaDmg > 0 && g_config.raDamage > 0.05f) {
            int newDmg = (int)std::round((float)s_baseRaDmg * g_config.raDamage);
            if (newDmg < 1) newDmg = 1;
            *(int*)((char*)raComp + off_raDmg) = newDmg;
        }
    }
    if (off_raCooldown) {
        float cur = *(float*)((char*)raComp + off_raCooldown);
        if (s_baseRaCooldown == 0.0f && cur > 0.1f) s_baseRaCooldown = cur;
        if (s_baseRaCooldown > 0.0f && g_config.raCooldown > 0.02f) {
            *(float*)((char*)raComp + off_raCooldown) = s_baseRaCooldown * g_config.raCooldown;
        }
    }
}

void RefreshRaSettings() {
    QueueAction([]() {
        if (s_currentWeaponComp) {
            ApplyRaSettings(s_currentWeaponComp);
        }
        static void* s_typeRa = nullptr;
        if (!s_typeRa) {
            void* c = FindClass("Assembly-CSharp", "", "StaffOfRa");
            if (c) s_typeRa = il2cpp_type_get_object(il2cpp_class_get_type(c));
        }
        if (s_typeRa && fn_FindAll) {
            void* arr = fn_FindAll(s_typeRa, mi_FindAll);
            if (arr) {
                unsigned count = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < count; i++) {
                    if (items[i]) ApplyRaSettings(items[i]);
                }
            }
        }
    });
}

void ReapplySpecialWeaponSettings() {
    QueueAction([]() {
        if (s_currentWeaponComp) {
            ApplyArtemisSettings(s_currentWeaponComp);
            ApplyThorSettings(s_currentWeaponComp);
            ApplyRaSettings(s_currentWeaponComp);
        }
    });
}

void TriggerSpecialWeapon() {
    EnsureAttached();
    if (s_currentWeaponType == 0) {
        LogAction("SpecialWeapon", LogType::Error, "No special weapon equipped to trigger");
        return;
    }

    // Apply Artemis, Thor, and Staff of Ra config before firing
    if (s_currentWeaponComp) {
        ApplyArtemisSettings(s_currentWeaponComp);
        ApplyThorSettings(s_currentWeaponComp);
        ApplyRaSettings(s_currentWeaponComp);
    }

    // 1. If monarch has ItemBasedRulerAbility, invoke Activate() natively
    // NOTE: Do NOT also call OnAnimUseItem() immediately after Activate() — Activate() triggers the
    // APSpecial animation which natively invokes OnAnimUseItem() -> TriggerItemAbility() once.
    // Calling both fired every Divine Weapon TWICE simultaneously (crashing StaffOfRa's coroutine!).
    if (s_currentWeaponIbra && s_classItemAbility) {
        static size_t s_offAnimRunning = 0;
        if (!s_offAnimRunning) s_offAnimRunning = FieldOffset(s_classItemAbility, "_isAbilityAnimationRunning");
        if (s_offAnimRunning && *(bool*)((char*)s_currentWeaponIbra + s_offAnimRunning)) {
            return; // Ability animation already in progress; avoid double-firing
        }
        void* mi_Activate = FindMethod(s_classItemAbility, "Activate", 0);
        if (mi_Activate) {
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_Activate, s_currentWeaponIbra, nullptr, &exc);
            if (!exc) {
                LogAction("SpecialWeapon", LogType::Success, "Activated %s ability!", GetWeaponEnglishName(s_currentWeaponType));
                return;
            }
        }
    }

    // 2. Fallback: Direct ItemOfPower.TriggerItemAbility()
    if (s_currentWeaponComp) {
        void* cItemOfPower = FindClass("Assembly-CSharp", "", "ItemOfPower");
        if (cItemOfPower) {
            size_t off_itemCooldown = FieldOffset(cItemOfPower, "_nextActivationTime");
            if (off_itemCooldown) {
                *(float*)((char*)s_currentWeaponComp + off_itemCooldown) = 0.0f;
            }
            void* mi_Trigger = FindMethod(cItemOfPower, "TriggerItemAbility", 0);
            if (mi_Trigger) {
                void* exc = nullptr;
                il2cpp_runtime_invoke(mi_Trigger, s_currentWeaponComp, nullptr, &exc);
                if (!exc) {
                    LogAction("SpecialWeapon", LogType::Success, "Triggered %s ability!", GetWeaponEnglishName(s_currentWeaponType));
                    return;
                }
            }
        }
    }

    LogAction("SpecialWeapon", LogType::Error, "Failed triggering special weapon ability");
}

static void SyncWeaponVisuals(void* player, void* rider, void* weaponGo, void* weaponComp, void* torchGo, void* torchSprite, bool equip) {
    void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    void* mi_SetActive = cGO ? FindMethod(cGO, "SetActive", 1) : nullptr;
    void* cBehaviour = FindClass("UnityEngine.CoreModule", "UnityEngine", "Behaviour");
    void* mi_set_enabled = cBehaviour ? FindMethod(cBehaviour, "set_enabled", 1) : nullptr;

    if (equip) {
        // 1. Hide torch so weapon is prominently displayed in monarch hand
        if (torchGo && mi_SetActive) {
            bool bFalse = false;
            void* aArgs[1] = { &bFalse };
            il2cpp_runtime_invoke(mi_SetActive, torchGo, aArgs, nullptr);
        }
        if (torchSprite && mi_set_enabled) {
            bool bFalse = false;
            void* bArgs[1] = { &bFalse };
            il2cpp_runtime_invoke(mi_set_enabled, torchSprite, bArgs, nullptr);
        }

        // 2. Activate weapon GameObject
        if (weaponGo && mi_SetActive) {
            bool bTrue = true;
            void* aArgs[1] = { &bTrue };
            il2cpp_runtime_invoke(mi_SetActive, weaponGo, aArgs, nullptr);
        }

        // 3. Ensure SpriteRenderers are enabled, on correct sorting layer, and in front of monarch
        void* cSR = FindClass("UnityEngine.CoreModule", "UnityEngine", "SpriteRenderer");
        void* cRenderer = FindClass("UnityEngine.CoreModule", "UnityEngine", "Renderer");
        void* mi_get_sortingLayerID = cRenderer ? FindMethod(cRenderer, "get_sortingLayerID", 0) : nullptr;
        void* mi_set_sortingLayerID = cRenderer ? FindMethod(cRenderer, "set_sortingLayerID", 1) : nullptr;
        void* mi_get_sortingOrder   = cRenderer ? FindMethod(cRenderer, "get_sortingOrder", 0) : nullptr;
        void* mi_set_sortingOrder   = cRenderer ? FindMethod(cRenderer, "set_sortingOrder", 1) : nullptr;

        int monarchSortingLayer = 0;
        int monarchSortingOrder = 10;
        void* monarchSR = rider ? fn_GetComponent(rider, il2cpp_type_get_object(il2cpp_class_get_type(cSR)), mi_GetComponent) : nullptr;
        if (!monarchSR && player) monarchSR = fn_GetComponent(player, il2cpp_type_get_object(il2cpp_class_get_type(cSR)), mi_GetComponent);

        if (monarchSR && mi_get_sortingLayerID && mi_get_sortingOrder) {
            void* resLayer = il2cpp_runtime_invoke(mi_get_sortingLayerID, monarchSR, nullptr, nullptr);
            if (resLayer) monarchSortingLayer = *(int*)il2cpp_object_unbox(resLayer);
            void* resOrder = il2cpp_runtime_invoke(mi_get_sortingOrder, monarchSR, nullptr, nullptr);
            if (resOrder) monarchSortingOrder = *(int*)il2cpp_object_unbox(resOrder);
        }

        void* cComp = FindClass("UnityEngine.CoreModule", "UnityEngine", "Component");
        void* mi_GCIC = cComp ? FindMethod(cComp, "GetComponentsInChildren", 2) : nullptr;
        if (mi_GCIC && weaponGo) {
            bool includeInactive = true;
            void* args[2] = { il2cpp_type_get_object(il2cpp_class_get_type(cSR)), &includeInactive };
            void* arrSR = il2cpp_runtime_invoke(mi_GCIC, weaponGo, args, nullptr);
            if (arrSR) {
                unsigned srCount = il2cpp_array_length(arrSR);
                void** srItems = (void**)((char*)arrSR + 0x20);
                for (unsigned i = 0; i < srCount; i++) {
                    if (!srItems[i]) continue;
                    if (mi_set_enabled) {
                        bool bTrue = true;
                        void* eArgs[1] = { &bTrue };
                        il2cpp_runtime_invoke(mi_set_enabled, srItems[i], eArgs, nullptr);
                    }
                    if (mi_set_sortingLayerID) {
                        void* lArgs[1] = { &monarchSortingLayer };
                        il2cpp_runtime_invoke(mi_set_sortingLayerID, srItems[i], lArgs, nullptr);
                    }
                    if (mi_set_sortingOrder) {
                        int weaponOrder = monarchSortingOrder + 2;
                        void* oArgs[1] = { &weaponOrder };
                        il2cpp_runtime_invoke(mi_set_sortingOrder, srItems[i], oArgs, nullptr);
                    }
                }
            }
        }

        // 4. Refresh monarch animation references (NEVER call Player.set_equippedItemOfPower with weaponComp pointer,
        // because set_equippedItemOfPower takes an int ItemType enum and unboxes the pointer as a garbage int,
        // which calls ItemBasedRulerAbility.SetItem(garbage) and immediately destroys the equipped weapon!)
        void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
        if (cPlayer && player) {
            void* mi_ResetAnim = FindMethod(cPlayer, "ResetAnimRefs", 0);
            if (mi_ResetAnim) il2cpp_runtime_invoke(mi_ResetAnim, player, nullptr, nullptr);
        }
    } else {
        // Unequip: Restore torch
        if (torchSprite && mi_set_enabled) {
            bool bTrue = true;
            void* bArgs[1] = { &bTrue };
            il2cpp_runtime_invoke(mi_set_enabled, torchSprite, bArgs, nullptr);
        }
        if (torchGo && mi_SetActive) {
            bool bTrue = true;
            void* bArgs[1] = { &bTrue };
            il2cpp_runtime_invoke(mi_SetActive, torchGo, bArgs, nullptr);
        }

        void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
        if (cPlayer && player) {
            void* mi_ResetAnim = FindMethod(cPlayer, "ResetAnimRefs", 0);
            if (mi_ResetAnim) il2cpp_runtime_invoke(mi_ResetAnim, player, nullptr, nullptr);
        }
    }
}

static void DoEquipSpecialWeapon(int weaponType) {
    EnsureAttached();
    void* player = GetCurrentPlayer();
    if (!player) {
        LogAction("SpecialWeapon", LogType::Error, "Failed: Player not found");
        return;
    }

    void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
    size_t off_torchSprite = cPlayer ? FieldOffset(cPlayer, "_torchSprite") : 0;
    size_t off_activeRider = cPlayer ? FieldOffset(cPlayer, "_activeRider") : 0;

    void* torchSprite = off_torchSprite ? *(void**)((char*)player + off_torchSprite) : nullptr;
    void* rider = off_activeRider ? *(void**)((char*)player + off_activeRider) : nullptr;

    void* cRider = FindClass("Assembly-CSharp", "", "Rider");
    size_t off_torchGo = cRider ? FieldOffset(cRider, "torch") : 0;
    void* torchGo = (rider && off_torchGo) ? *(void**)((char*)rider + off_torchGo) : nullptr;

    void* cTransform = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
    void* mi_get_parent = cTransform ? FindMethod(cTransform, "get_parent", 0) : nullptr;

    void* ibra = GetPlayerRulerAbility(player);

    // Unequip action
    if (weaponType == 0) {
        if (ibra && s_classItemAbility) {
            void* mi_SetItem = FindMethod(s_classItemAbility, "SetItem", 1);
            void* mi_SetLocal = FindMethod(s_classItemAbility, "SetRulerItemLocal", 1);
            void* mi_get_CurrentItem = FindMethod(s_classItemAbility, "get_CurrentItem", 0);
            int zero = 0;
            void* args[1] = { &zero };
            if (mi_SetItem) {
                void* exc = nullptr;
                il2cpp_runtime_invoke(mi_SetItem, ibra, args, &exc);
            }
            void* remItem = mi_get_CurrentItem ? il2cpp_runtime_invoke(mi_get_CurrentItem, ibra, nullptr, nullptr) : nullptr;
            if (remItem && mi_SetLocal) {
                void* exc = nullptr;
                il2cpp_runtime_invoke(mi_SetLocal, ibra, args, &exc);
            }
        } else {
            if (s_currentWeaponGo) {
                void* cObject = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
                void* mi_Destroy = cObject ? FindMethod(cObject, "Destroy", 1) : nullptr;
                if (mi_Destroy) {
                    void* dArgs[1] = { s_currentWeaponGo };
                    il2cpp_runtime_invoke(mi_Destroy, nullptr, dArgs, nullptr);
                }
            }
            SyncWeaponVisuals(player, rider, nullptr, nullptr, torchGo, torchSprite, false);
        }

        s_currentWeaponGo = nullptr;
        s_currentWeaponComp = nullptr;
        s_currentWeaponIbra = nullptr;
        s_currentWeaponType = 0;

        LogAction("SpecialWeapon", LogType::Success, "Unequipped special weapon");
        return;
    }

    // Safe Cross-Campaign Validation:
    // Norse special weapons (1-4): Norse Lands (Biome 3 or 4)
    // Olympus special weapons (5-8): Call of Olympus (Biome 5)
    // Pharaoh Lands special weapons (9-12): Pharaoh Lands / Egypt (Biome 6)
    int activeBiome = GetActiveBiomeIndex();
    bool isNorse = (weaponType >= 1 && weaponType <= 4);
    bool isOlympus = (weaponType >= 5 && weaponType <= 8);
    bool isEgypt = (weaponType >= 9 && weaponType <= 12);

    if (isNorse && activeBiome != 3 && activeBiome != 4) {
        LogAction("SpecialWeapon", LogType::Error, "Cannot equip %s: Norse Lands only (Current campaign is not Norse Lands)", GetWeaponEnglishName(weaponType));
        return;
    }
    if (isOlympus && activeBiome != 5) {
        LogAction("SpecialWeapon", LogType::Error, "Cannot equip %s: Call of Olympus only (Current campaign is not Call of Olympus)", GetWeaponEnglishName(weaponType));
        return;
    }
    if (isEgypt && activeBiome != 6) {
        LogAction("SpecialWeapon", LogType::Error, "Cannot equip %s: Pharaoh Lands only (Current campaign is not Pharaoh Lands)", GetWeaponEnglishName(weaponType));
        return;
    }

    // Unlock the relic in CampaignSaveData (Player.LockState.Unlocked = 2) so Norse Lands / Olympus shrines & abilities accept it
    void* cSave = FindClass("Assembly-CSharp", "", "CampaignSaveData");
    if (cSave) {
        void* mi_get_current = FindMethod(cSave, "get_current", 0);
        if (mi_get_current) {
            void* saveData = il2cpp_runtime_invoke(mi_get_current, nullptr, nullptr, nullptr);
            if (saveData) {
                void* mi_SetLock = FindMethod(cSave, "SetRulerItemLockState", 2);
                if (mi_SetLock) {
                    int lockStateUnlocked = 2; // Player.LockState.Unlocked = 2 (Restricted=0, Locked=1, Unlocked=2)
                    void* lArgs[2] = { &weaponType, &lockStateUnlocked };
                    il2cpp_runtime_invoke(mi_SetLock, saveData, lArgs, nullptr);
                }
                size_t off_itemStatuses = FieldOffset(cSave, "itemOfPowerStatuses");
                if (off_itemStatuses) {
                    void* arrSt = *(void**)((char*)saveData + off_itemStatuses);
                    if (arrSt && il2cpp_array_length) {
                        unsigned stLen = il2cpp_array_length(arrSt);
                        if ((unsigned)weaponType < stLen) {
                            // 2 = Player.LockState.Unlocked in CampaignSaveData.itemOfPowerStatuses
                            int* stItems = (int*)((char*)arrSt + 0x20);
                            stItems[weaponType] = 2;
                        }
                    }
                }
            }
        }
    }

    // Ensure BiomeHolder.Inst.curBiomeAssets has initialized its _itemOfPowerPairs dictionary
    void* cHolder = FindClass("Assembly-CSharp", "", "BiomeHolder");
    void* cAssets = FindClass("Assembly-CSharp", "", "BiomeSpecificAssets");
    if (cHolder && cAssets) {
        void* holder = nullptr;
        void* fInst = il2cpp_class_get_field_from_name ? il2cpp_class_get_field_from_name(cHolder, "inst") : nullptr;
        if (fInst && il2cpp_field_static_get_value) il2cpp_field_static_get_value(fInst, &holder);
        if (!holder) {
            void* mi_getInst = FindMethod(cHolder, "get_Inst", 0);
            if (mi_getInst) holder = il2cpp_runtime_invoke(mi_getInst, nullptr, nullptr, nullptr);
        }
        if (holder) {
            size_t off_curAssets = FieldOffset(cHolder, "<curBiomeAssets>k__BackingField");
            if (!off_curAssets) off_curAssets = FieldOffset(cHolder, "curBiomeAssets");
            if (!off_curAssets) off_curAssets = FieldOffset(cHolder, "_curBiomeAssets");
            void* curAssets = off_curAssets ? *(void**)((char*)holder + off_curAssets) : nullptr;
            if (curAssets) {
                void* mi_GetItemByType = FindMethod(cAssets, "GetItemOfPowerByType", 1);
                void* mi_InitPairs = FindMethod(cAssets, "InitializeRulerItemPairs", 0);
                if (mi_GetItemByType) {
                    void* gArgs[1] = { &weaponType };
                    void* exc = nullptr;
                    void* found = il2cpp_runtime_invoke(mi_GetItemByType, curAssets, gArgs, &exc);
                    if (!found && mi_InitPairs) {
                        il2cpp_runtime_invoke(mi_InitPairs, curAssets, nullptr, nullptr);
                    }
                }
            }
        }
    }

    void* prefab = FindWeaponPrefab(weaponType);
    if (!prefab) {
        LogAction("SpecialWeapon", LogType::Error, "Failed: Prefab for %s not found in any biome dataset", GetWeaponEnglishName(weaponType));
        return;
    }

    // ── PATH A: Native ItemBasedRulerAbility (Norse / Olympus / Custom Monarchs) ───
    if (ibra) {
        void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
        void* mi_SetActive = cGO ? FindMethod(cGO, "SetActive", 1) : nullptr;
        void* cBehaviour = FindClass("UnityEngine.CoreModule", "UnityEngine", "Behaviour");
        void* mi_set_enabled = cBehaviour ? FindMethod(cBehaviour, "set_enabled", 1) : nullptr;

        // Ensure ibra GameObject and component are active & enabled, and linked to current _activeRider and player
        void* ibraGo = fn_get_gameObject ? fn_get_gameObject(ibra, mi_get_gameObject) : nullptr;
        if (ibraGo && mi_SetActive) {
            bool bTrue = true;
            void* aArgs[1] = { &bTrue };
            il2cpp_runtime_invoke(mi_SetActive, ibraGo, aArgs, nullptr);
        }
        if (mi_set_enabled) {
            bool bTrue = true;
            void* eArgs[1] = { &bTrue };
            il2cpp_runtime_invoke(mi_set_enabled, ibra, eArgs, nullptr);
        }

        size_t off_ibraRider = FieldOffset(s_classItemAbility, "_rider");
        size_t off_ibraHolder = FieldOffset(s_classItemAbility, "_itemOfPowerHolder");
        size_t off_ibraItem = FieldOffset(s_classItemAbility, "_itemOfPower");
        size_t off_ibraType = FieldOffset(s_classItemAbility, "<CurrentItemType>k__BackingField");
        if (off_ibraRider && rider) {
            *(void**)((char*)ibra + off_ibraRider) = rider;
        }
        void* cRulerBase = FindClass("Assembly-CSharp", "", "RulerAbility");
        size_t off_rulerPlayer = cRulerBase ? FieldOffset(cRulerBase, "<player>k__BackingField") : 0;
        if (off_rulerPlayer && player) {
            *(void**)((char*)ibra + off_rulerPlayer) = player;
        }

        // First invoke Player.set_equippedItemOfPower(weaponType) (the game's master equip setter)
        void* mi_setEquippedItem = cPlayer ? FindMethod(cPlayer, "set_equippedItemOfPower", 1) : nullptr;
        if (mi_setEquippedItem) {
            void* eqArgs[1] = { &weaponType };
            void* eqExc = nullptr;
            il2cpp_runtime_invoke(mi_setEquippedItem, player, eqArgs, &eqExc);
        }

        void* mi_SetItem = FindMethod(s_classItemAbility, "SetItem", 1);
        void* mi_SetLocal = FindMethod(s_classItemAbility, "SetRulerItemLocal", 1);
        void* mi_get_CurrentItem = FindMethod(s_classItemAbility, "get_CurrentItem", 0);

        void* itemOfPower = mi_get_CurrentItem ? il2cpp_runtime_invoke(mi_get_CurrentItem, ibra, nullptr, nullptr) : nullptr;
        if ((!itemOfPower || !IsUnityObjectAlive(itemOfPower)) && mi_SetLocal) {
            void* sArgs[1] = { &weaponType };
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_SetLocal, ibra, sArgs, &exc);
            if (mi_get_CurrentItem) {
                itemOfPower = il2cpp_runtime_invoke(mi_get_CurrentItem, ibra, nullptr, nullptr);
            }
        }
        if ((!itemOfPower || !IsUnityObjectAlive(itemOfPower)) && mi_SetItem) {
            void* sArgs[1] = { &weaponType };
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_SetItem, ibra, sArgs, &exc);
            if (mi_get_CurrentItem) {
                itemOfPower = il2cpp_runtime_invoke(mi_get_CurrentItem, ibra, nullptr, nullptr);
            }
        }
        if ((!itemOfPower || !IsUnityObjectAlive(itemOfPower)) && off_ibraItem) {
            itemOfPower = *(void**)((char*)ibra + off_ibraItem);
        }

        // If SetRulerItemLocal/SetItem saved to CampaignSaveData but failed to instantiate _itemOfPower into _itemOfPowerHolder
        // (e.g. due to _itemOfPowerCrpcHeader or uninitialized biome pairs), instantiate the prefab directly into _itemOfPowerHolder!
        void* holderGo = off_ibraHolder ? *(void**)((char*)ibra + off_ibraHolder) : nullptr;
        if ((!itemOfPower || !IsUnityObjectAlive(itemOfPower)) && holderGo && IsUnityObjectAlive(holderGo)) {
            void* prefabGo = fn_get_gameObject ? fn_get_gameObject(prefab, mi_get_gameObject) : prefab;
            void* cObject = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
            void* mi_Instantiate = cObject ? FindMethod(cObject, "Instantiate", 1) : nullptr;
            if (mi_Instantiate && prefabGo) {
                void* iArgs[1] = { prefabGo };
                void* iExc = nullptr;
                void* spawned = il2cpp_runtime_invoke(mi_Instantiate, nullptr, iArgs, &iExc);
                if (!iExc && spawned) {
                    void* spawnedGo = fn_get_gameObject ? fn_get_gameObject(spawned, mi_get_gameObject) : spawned;
                    void* holderTr = fn_go_get_transform ? fn_go_get_transform(holderGo, mi_go_get_transform) : nullptr;
                    void* weaponTr = (spawnedGo && fn_go_get_transform) ? fn_go_get_transform(spawnedGo, mi_go_get_transform) : nullptr;
                    if (weaponTr && holderTr) {
                        void* mi_SetParent = FindMethod(cTransform, "SetParent", 2);
                        if (mi_SetParent) {
                            bool worldPosStays = false;
                            void* pArgs[2] = { holderTr, &worldPosStays };
                            il2cpp_runtime_invoke(mi_SetParent, weaponTr, pArgs, nullptr);
                        }
                        void* mi_setPos = FindMethod(cTransform, "set_localPosition", 1);
                        if (mi_setPos) {
                            Vector3 zeroPos{ 0.0f, 0.0f, 0.0f };
                            void* posArgs[1] = { &zeroPos };
                            il2cpp_runtime_invoke(mi_setPos, weaponTr, posArgs, nullptr);
                        }
                        void* mi_setScale = FindMethod(cTransform, "set_localScale", 1);
                        if (mi_setScale) {
                            Vector3 oneScale{ 1.0f, 1.0f, 1.0f };
                            void* scArgs[1] = { &oneScale };
                            il2cpp_runtime_invoke(mi_setScale, weaponTr, scArgs, nullptr);
                        }
                    }
                    void* cItemOfPower = FindClass("Assembly-CSharp", "", "ItemOfPower");
                    void* tItemOfPower = cItemOfPower ? il2cpp_type_get_object(il2cpp_class_get_type(cItemOfPower)) : nullptr;
                    itemOfPower = (spawnedGo && tItemOfPower && fn_GetComponent) ? fn_GetComponent(spawnedGo, tItemOfPower, mi_GetComponent) : nullptr;
                    if (itemOfPower) {
                        if (off_ibraItem) *(void**)((char*)ibra + off_ibraItem) = itemOfPower;
                        if (off_ibraType) *(int*)((char*)ibra + off_ibraType) = weaponType;
                    }
                }
            }
        }

        if (itemOfPower && IsUnityObjectAlive(itemOfPower)) {
            s_currentWeaponIbra = ibra;
            s_currentWeaponComp = itemOfPower;
            s_currentWeaponGo   = fn_get_gameObject ? fn_get_gameObject(itemOfPower, mi_get_gameObject) : nullptr;
            s_currentWeaponType = weaponType;

            // Guarantee _itemOfPowerHolder and weapon GameObject are active and visible in the monarch's hands
            if (holderGo && IsUnityObjectAlive(holderGo) && mi_SetActive) {
                bool bTrue = true;
                void* aArgs[1] = { &bTrue };
                il2cpp_runtime_invoke(mi_SetActive, holderGo, aArgs, nullptr);
            }
            if (s_currentWeaponGo && IsUnityObjectAlive(s_currentWeaponGo) && mi_SetActive) {
                bool bTrue = true;
                void* aArgs[1] = { &bTrue };
                il2cpp_runtime_invoke(mi_SetActive, s_currentWeaponGo, aArgs, nullptr);
            }

            // Ensure all SpriteRenderers on the equipped artifact are enabled and rendered in front of the monarch,
            // and hide the default torch if still active so the artifact is clearly held in the monarch's hands
            SyncWeaponVisuals(player, rider, s_currentWeaponGo, itemOfPower, torchGo, torchSprite, true);

            // Restore native shader emission, ambient response, saturation, and particles on ItemBasedRulerAbility
            void* mi_RestoreEmission = FindMethod(s_classItemAbility, "RestoreEmissionIntensity", 0);
            void* mi_RestoreAmbient  = FindMethod(s_classItemAbility, "RestoreAmbientResponse", 0);
            void* mi_Saturate        = FindMethod(s_classItemAbility, "SaturateAbilitySource", 0);
            void* mi_StartParticles  = FindMethod(s_classItemAbility, "StartParticles", 0);
            if (mi_RestoreEmission) il2cpp_runtime_invoke(mi_RestoreEmission, ibra, nullptr, nullptr);
            if (mi_RestoreAmbient)  il2cpp_runtime_invoke(mi_RestoreAmbient, ibra, nullptr, nullptr);
            if (mi_Saturate)        il2cpp_runtime_invoke(mi_Saturate, ibra, nullptr, nullptr);
            if (mi_StartParticles)  il2cpp_runtime_invoke(mi_StartParticles, ibra, nullptr, nullptr);

            void* cItemOfPower = FindClass("Assembly-CSharp", "", "ItemOfPower");
            if (cItemOfPower) {
                size_t off_itemPlayer = FieldOffset(cItemOfPower, "_player");
                if (off_itemPlayer) {
                    *(void**)((char*)itemOfPower + off_itemPlayer) = player;
                }
                size_t off_itemCooldown = FieldOffset(cItemOfPower, "_nextActivationTime");
                if (off_itemCooldown) {
                    *(float*)((char*)itemOfPower + off_itemCooldown) = 0.0f;
                }
            }

            // Apply Thor or Artemis settings immediately after equip
            if (weaponType == 1) ApplyThorSettings(itemOfPower);
            if (weaponType == 7) ApplyArtemisSettings(itemOfPower);

            LogAction("SpecialWeapon", LogType::Success, "Equipped %s into royal hands!", GetWeaponEnglishName(weaponType));
            return;
        }
        // Note: If ibra returned null itemOfPower, fall through cleanly to PATH B (direct prefab instantiation & attachment)!
    }

    // Clean up previous manual weapon if falling back to PATH B
    if (s_currentWeaponGo && !s_currentWeaponIbra) {
        void* cObject = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
        void* mi_Destroy = cObject ? FindMethod(cObject, "Destroy", 1) : nullptr;
        if (mi_Destroy) {
            void* dArgs[1] = { s_currentWeaponGo };
            il2cpp_runtime_invoke(mi_Destroy, nullptr, dArgs, nullptr);
        }
        s_currentWeaponGo = nullptr;
        s_currentWeaponComp = nullptr;
    }

    // ── PATH B: Fallback Direct Attachment (Classic Medieval & Shogun Monarchs) ────
    void* prefabGo = fn_get_gameObject ? fn_get_gameObject(prefab, mi_get_gameObject) : prefab;
    void* cObject = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
    void* mi_Instantiate = cObject ? FindMethod(cObject, "Instantiate", 1) : nullptr;
    if (!mi_Instantiate) {
        LogAction("SpecialWeapon", LogType::Error, "Failed: Object.Instantiate method not found");
        return;
    }

    void* args[1] = { prefabGo };
    void* exc = nullptr;
    void* spawned = il2cpp_runtime_invoke(mi_Instantiate, nullptr, args, &exc);
    if (exc || !spawned) {
        LogAction("SpecialWeapon", LogType::Error, "Failed instantiating weapon prefab");
        return;
    }

    void* spawnedGo = fn_get_gameObject ? fn_get_gameObject(spawned, mi_get_gameObject) : spawned;

    // Attach to monarch hand transform (torch parent or rider)
    void* torchTr = torchGo ? (fn_go_get_transform ? fn_go_get_transform(torchGo, mi_go_get_transform) : nullptr) : nullptr;
    void* handTr = (torchTr && mi_get_parent) ? il2cpp_runtime_invoke(mi_get_parent, torchTr, nullptr, nullptr) : torchTr;
    void* targetTr = handTr ? handTr : (rider ? (fn_get_transform ? fn_get_transform(rider, mi_get_transform) : nullptr) : (fn_get_transform ? fn_get_transform(player, mi_get_transform) : nullptr));

    void* weaponTr = (spawnedGo && fn_go_get_transform) ? fn_go_get_transform(spawnedGo, mi_go_get_transform) : nullptr;

    if (weaponTr && targetTr) {
        void* mi_SetParent = FindMethod(cTransform, "SetParent", 2);
        if (mi_SetParent) {
            bool worldPositionStays = false;
            void* pArgs[2] = { targetTr, &worldPositionStays };
            il2cpp_runtime_invoke(mi_SetParent, weaponTr, pArgs, nullptr);
        } else {
            void* mi_SetParent1 = FindMethod(cTransform, "SetParent", 1);
            if (mi_SetParent1) {
                void* pArgs[1] = { targetTr };
                il2cpp_runtime_invoke(mi_SetParent1, weaponTr, pArgs, nullptr);
            }
        }

        void* mi_setPos = FindMethod(cTransform, "set_localPosition", 1);
        if (mi_setPos) {
            Vector3 posOffset{ 0.0f, 0.0f, 0.0f };
            void* posArgs[1] = { &posOffset };
            il2cpp_runtime_invoke(mi_setPos, weaponTr, posArgs, nullptr);
        }

        void* mi_setScale = FindMethod(cTransform, "set_localScale", 1);
        if (mi_setScale) {
            Vector3 sc{ 1.0f, 1.0f, 1.0f };
            void* scArgs[1] = { &sc };
            il2cpp_runtime_invoke(mi_setScale, weaponTr, scArgs, nullptr);
        }
    }

    // Find ItemOfPower component on the spawned object
    void* cItemOfPower = FindClass("Assembly-CSharp", "", "ItemOfPower");
    void* tItemOfPower = cItemOfPower ? il2cpp_type_get_object(il2cpp_class_get_type(cItemOfPower)) : nullptr;
    void* weaponComp = (spawnedGo && tItemOfPower && fn_GetComponent) ? fn_GetComponent(spawnedGo, tItemOfPower, mi_GetComponent) : nullptr;
    if (!weaponComp) weaponComp = spawnedGo;

    // Synchronize visual renderers, torch suppression, and monarch animation model
    SyncWeaponVisuals(player, rider, spawnedGo, weaponComp, torchGo, torchSprite, true);

    if (weaponComp && cItemOfPower) {
        size_t off_itemPlayer = FieldOffset(cItemOfPower, "_player");
        if (off_itemPlayer) {
            *(void**)((char*)weaponComp + off_itemPlayer) = player;
        }
        size_t off_itemCooldown = FieldOffset(cItemOfPower, "_nextActivationTime");
        if (off_itemCooldown) {
            *(float*)((char*)weaponComp + off_itemCooldown) = 0.0f;
        }
    }

    s_currentWeaponGo   = spawnedGo;
    s_currentWeaponComp = weaponComp;
    s_currentWeaponIbra = nullptr;
    s_currentWeaponType = weaponType;

    // Apply weapon settings immediately after equip
    if (weaponType == 1 && weaponComp) ApplyThorSettings(weaponComp);
    if (weaponType == 7 && weaponComp) ApplyArtemisSettings(weaponComp);

    LogAction("SpecialWeapon", LogType::Success, "Equipped %s into royal hands!", GetWeaponEnglishName(weaponType));
}

void EquipSpecialWeapon(int weaponType) {
    QueueAction([weaponType]() { DoEquipSpecialWeapon(weaponType); });
}

// ── Event-Driven DroppableCurrency Cache & Banker Vault / QoL Features ──────────────────────────
#include <unordered_set>

static SRWLOCK s_coinCacheLock = SRWLOCK_INIT;
static std::unordered_set<void*> s_liveDroppableCurrencies;
static void* s_coinSeededKingdom = nullptr;

typedef void (*t_CoinLifecycle)(void* self, const void* mi);
static t_CoinLifecycle o_DroppableCurrencyOnEnable = nullptr;
static t_CoinLifecycle o_DroppableCurrencyOnDisable = nullptr;

static void hk_DroppableCurrencyOnEnable(void* self, const void* mi) {
    if (o_DroppableCurrencyOnEnable) o_DroppableCurrencyOnEnable(self, mi);
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_coinCacheLock);
        if (s_liveDroppableCurrencies.size() > 512) {
            for (auto it = s_liveDroppableCurrencies.begin(); it != s_liveDroppableCurrencies.end(); ) {
                if (!*it || !IsUnityObjectAlive(*it)) it = s_liveDroppableCurrencies.erase(it);
                else ++it;
            }
        }
        s_liveDroppableCurrencies.insert(self);
        ReleaseSRWLockExclusive(&s_coinCacheLock);
    }
}

void ResetDroppableCurrencyCache() {
    AcquireSRWLockExclusive(&s_coinCacheLock);
    s_liveDroppableCurrencies.clear();
    s_coinSeededKingdom = nullptr;
    ReleaseSRWLockExclusive(&s_coinCacheLock);
}

static void hk_DroppableCurrencyOnDisable(void* self, const void* mi) {
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_coinCacheLock);
        s_liveDroppableCurrencies.erase(self);
        ReleaseSRWLockExclusive(&s_coinCacheLock);
    }
    if (o_DroppableCurrencyOnDisable) o_DroppableCurrencyOnDisable(self, mi);
}

void InitDroppableCurrencyCache() {
    void* cDropCur = FindClass("Assembly-CSharp", "", "DroppableCurrency");
    if (cDropCur) {
        HookMethod(cDropCur, "OnEnable", 0, (void*)hk_DroppableCurrencyOnEnable, (void**)&o_DroppableCurrencyOnEnable);
        HookMethod(cDropCur, "OnDisable", 0, (void*)hk_DroppableCurrencyOnDisable, (void**)&o_DroppableCurrencyOnDisable);
    }
}

void* GetKingdomSingleton() {
    static void* s_cMgr = nullptr;
    static void* s_miInst = nullptr;
    static void* s_miGetK = nullptr;
    static size_t s_offK = 0;
    static bool s_inited = false;
    if (!s_inited) {
        s_cMgr = FindClass("Assembly-CSharp", "", "Managers");
        if (s_cMgr) {
            s_miInst = FindMethod(s_cMgr, "get_Inst", 0);
            s_miGetK = FindMethod(s_cMgr, "get_kingdom", 0);
            s_offK = FieldOffset(s_cMgr, "kingdom");
            if (!s_offK) s_offK = FieldOffset(s_cMgr, "_kingdom");
            if (!s_offK) s_offK = FieldOffset(s_cMgr, "<kingdom>k__BackingField");
        }
        s_inited = true;
    }
    if (!s_miInst) return nullptr;
    typedef void* (*t_get_Inst)(const void*);
    void* mgr = ((t_get_Inst)MethodPtr(s_miInst))(s_miInst);
    if (!mgr || !IsUnityObjectAlive(mgr)) return nullptr;
    if (s_miGetK) {
        typedef void* (*t_get_k)(void*, const void*);
        void* k = ((t_get_k)MethodPtr(s_miGetK))(mgr, s_miGetK);
        if (k && IsUnityObjectAlive(k)) return k;
    }
    if (s_offK) {
        void* k = *(void**)((char*)mgr + s_offK);
        if (k && IsUnityObjectAlive(k)) return k;
    }
    return nullptr;
}

int g_activeKnightSide = 0; // 0 = default/balanced, -1 = West (Left), 1 = East (Right)

static void EnsureBankFields(size_t& outOffCastle, size_t& outOffBanker, size_t& outOffCastleCoins, size_t& outOffBankerStashed, void*& outMiCastleSetStash, void*& outMiBankerSetStash) {
    static size_t s_offCastle = 0;
    static size_t s_offBanker = 0;
    static size_t s_offCastleCoins = 0;
    static size_t s_offBankerStashed = 0;
    static void*  s_miCastleSetStash = nullptr;
    static void*  s_miBankerSetStash = nullptr;
    static bool s_inited = false;
    if (!s_inited) {
        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        if (cKingdom) {
            s_offCastle = FieldOffset(cKingdom, "<castle>k__BackingField");
            if (!s_offCastle) s_offCastle = FieldOffset(cKingdom, "castle");
            s_offBanker = FieldOffset(cKingdom, "banker");
            if (!s_offBanker) s_offBanker = FieldOffset(cKingdom, "<banker>k__BackingField");
        }
        void* cCastle = FindClass("Assembly-CSharp", "", "Castle");
        if (cCastle) {
            s_offCastleCoins = FieldOffset(cCastle, "_currentCoinCount");
            if (!s_offCastleCoins) s_offCastleCoins = FieldOffset(cCastle, "currentCoinCount");
            s_miCastleSetStash = FindMethod(cCastle, "SetStash", 1);
        }
        void* cBanker = FindClass("Assembly-CSharp", "", "Banker");
        if (cBanker) {
            s_offBankerStashed = FieldOffset(cBanker, "_stashedCoins");
            if (!s_offBankerStashed) s_offBankerStashed = FieldOffset(cBanker, "stashedCoins");
            s_miBankerSetStash = FindMethod(cBanker, "SetStash", 1);
        }
        s_inited = true;
    }
    outOffCastle = s_offCastle;
    outOffBanker = s_offBanker;
    outOffCastleCoins = s_offCastleCoins;
    outOffBankerStashed = s_offBankerStashed;
    outMiCastleSetStash = s_miCastleSetStash;
    outMiBankerSetStash = s_miBankerSetStash;
}

static void* s_cachedBanker = nullptr;
static DWORD s_lastBankerFindTick = 0;

void ResetBankCache() {
    s_cachedBanker = nullptr;
    s_lastBankerFindTick = 0;
}

static inline int SanitizeVaultCoins(int v) {
    return (v >= 0 && v <= 5000000) ? v : -1;
}

static inline bool IsActiveComponent(void* comp) {
    if (!comp || !IsUnityObjectAlive(comp)) return false;
    if (fn_get_gameObject && fn_ActiveInHier) {
        void* go = fn_get_gameObject(comp, mi_get_gameObject);
        return go && IsUnityObjectAlive(go) && fn_ActiveInHier(go, mi_ActiveInHier);
    }
    return true;
}

static void* GetBankerComponent(void* kingdom) {
    if (kingdom) {
        size_t offCastle = 0, offBanker = 0, offCastleCoins = 0, offBankerStashed = 0;
        void *miCastleSetStash = nullptr, *miBankerSetStash = nullptr;
        EnsureBankFields(offCastle, offBanker, offCastleCoins, offBankerStashed, miCastleSetStash, miBankerSetStash);
        if (offBanker) {
            void* b = *(void**)((char*)kingdom + offBanker);
            if (b && IsUnityObjectAlive(b)) {
                s_cachedBanker = b;
                return b;
            }
        }
    }

    if (s_cachedBanker && IsUnityObjectAlive(s_cachedBanker)) {
        return s_cachedBanker;
    }
    s_cachedBanker = nullptr;

    // Fallback: Scene lookup throttled to once every 10 seconds to guarantee zero frame stutter
    DWORD now = GetTickCount();
    if (now - s_lastBankerFindTick >= 10000) {
        s_lastBankerFindTick = now;
        static void* s_typeBanker = nullptr;
        if (!s_typeBanker) {
            void* cBanker = FindClass("Assembly-CSharp", "", "Banker");
            if (cBanker) s_typeBanker = il2cpp_type_get_object(il2cpp_class_get_type(cBanker));
        }
        if (s_typeBanker && fn_FindAll) {
            void* arr = fn_FindAll(s_typeBanker, mi_FindAll);
            if (arr && il2cpp_array_length(arr) > 0) {
                void* b = *(void**)((char*)arr + 0x20);
                if (b && IsUnityObjectAlive(b)) {
                    s_cachedBanker = b;
                    return b;
                }
            }
        }
    }
    return nullptr;
}

bool IsBankUnlocked() {
    if (!IsGamePlaying()) return false;
    void* k = GetKingdomSingleton();
    if (!k) return false;

    // 1. Check if Banker NPC is alive in the world (most reliable signal)
    void* banker = GetBankerComponent(k);
    if (banker && IsUnityObjectAlive(banker)) {
        return true;
    }

    // 2. Check Castle tier via EnsureBankFields: if castle vault field resolved AND
    //    castle has a valid coin-count field, the castle is at tier 4+ (stone keep).
    //    This covers cases where the Banker NPC hasn't spawned yet but the castle is built.
    size_t offCastle = 0, offBanker = 0, offCastleCoins = 0, offBankerStashed = 0;
    void *miCastleSetStash = nullptr, *miBankerSetStash = nullptr;
    EnsureBankFields(offCastle, offBanker, offCastleCoins, offBankerStashed, miCastleSetStash, miBankerSetStash);

    if (offCastle && offCastleCoins) {
        void* castle = *(void**)((char*)k + offCastle);
        if (castle && IsActiveComponent(castle)) {
            // Castle is live and has a vault field resolved — it is at tier 4+ (stone keep).
            // Additionally validate by reading the coin value: if it is non-negative the
            // castle treasury is initialized and the banker service is available.
            int vaultCoins = SanitizeVaultCoins(*(int*)((char*)castle + offCastleCoins));
            if (vaultCoins >= 0) return true;
            // Even if coins are 0 (new castle), the field resolved means tier 4 is built.
            return true;
        }
    }

    // 3. Fall back to castle level field scan
    static void* cKingdom2 = nullptr;
    if (!cKingdom2) cKingdom2 = FindClass("Assembly-CSharp", "", "Kingdom");
    static size_t s_offCastle2 = 0;
    if (!s_offCastle2 && cKingdom2) {
        s_offCastle2 = FieldOffset(cKingdom2, "<castle>k__BackingField");
        if (!s_offCastle2) s_offCastle2 = FieldOffset(cKingdom2, "castle");
    }
    if (s_offCastle2) {
        void* castle = *(void**)((char*)k + s_offCastle2);
        if (castle && IsActiveComponent(castle)) {
            static void* cCastle = nullptr;
            if (!cCastle) cCastle = FindClass("Assembly-CSharp", "", "Castle");
            static size_t s_offLevel = 0;
            static void* s_miGetLevel = nullptr;
            static bool s_castleLvlInited = false;
            if (!s_castleLvlInited && cCastle) {
                s_offLevel = FieldOffset(cCastle, "level");
                if (!s_offLevel) s_offLevel = FieldOffset(cCastle, "_level");
                s_miGetLevel = FindMethod(cCastle, "get_level", 0);
                s_castleLvlInited = true;
            }
            if (s_miGetLevel && MethodPtr(s_miGetLevel)) {
                typedef int (*t_GetLevel)(void*, const void*);
                if (((t_GetLevel)MethodPtr(s_miGetLevel))(castle, s_miGetLevel) >= 3) return true;
            } else if (s_offLevel) {
                int lvl = *(int*)((char*)castle + s_offLevel);
                if (lvl >= 3) return true;
            }
        }
    }
    return false;
}

int GetBankVaultCoins() {
    if (!IsBankUnlocked()) return 0;
    void* k = GetKingdomSingleton();
    if (!k) return 0;
    size_t offCastle = 0, offBanker = 0, offCastleCoins = 0, offBankerStashed = 0;
    void *miCastleSetStash = nullptr, *miBankerSetStash = nullptr;
    EnsureBankFields(offCastle, offBanker, offCastleCoins, offBankerStashed, miCastleSetStash, miBankerSetStash);

    void* castle = offCastle ? *(void**)((char*)k + offCastle) : nullptr;
    void* banker = GetBankerComponent(k);

    int castleCoins = -1;
    if (castle && IsActiveComponent(castle) && offCastleCoins) {
        castleCoins = SanitizeVaultCoins(*(int*)((char*)castle + offCastleCoins));
    }
    int bankerCoins = -1;
    if (banker && IsUnityObjectAlive(banker) && offBankerStashed) {
        bankerCoins = SanitizeVaultCoins(*(int*)((char*)banker + offBankerStashed));
    }

    int best = -1;
    if (castleCoins >= 0 && bankerCoins >= 0) {
        best = (castleCoins > bankerCoins) ? castleCoins : bankerCoins;
    } else if (castleCoins >= 0) {
        best = castleCoins;
    } else if (bankerCoins >= 0) {
        best = bankerCoins;
    }
    if (best < 0 || best > 5000000) return 0;

    // Self-healing synchronization: align only with validated in-bounds coin totals
    if (best > 0) {
        if (castle && IsActiveComponent(castle) && offCastleCoins && castleCoins != best) {
            *(int*)((char*)castle + offCastleCoins) = best;
            if (miCastleSetStash) {
                void* args[1] = { &best };
                il2cpp_runtime_invoke(miCastleSetStash, castle, args, nullptr);
            }
        }
        if (banker && IsUnityObjectAlive(banker) && offBankerStashed && bankerCoins != best) {
            *(int*)((char*)banker + offBankerStashed) = best;
            if (miBankerSetStash) {
                void* args[1] = { &best };
                il2cpp_runtime_invoke(miBankerSetStash, banker, args, nullptr);
            }
        }
    }
    return best;
}

void AddCoinsToBankVaultDirect(int amount) {
    if (amount <= 0) return;
    void* k = GetKingdomSingleton();
    if (!k) return;
    size_t offCastle = 0, offBanker = 0, offCastleCoins = 0, offBankerStashed = 0;
    void *miCastleSetStash = nullptr, *miBankerSetStash = nullptr;
    EnsureBankFields(offCastle, offBanker, offCastleCoins, offBankerStashed, miCastleSetStash, miBankerSetStash);

    void* castle = offCastle ? *(void**)((char*)k + offCastle) : nullptr;
    void* banker = GetBankerComponent(k);

    int curCastle = (castle && IsActiveComponent(castle) && offCastleCoins)
        ? SanitizeVaultCoins(*(int*)((char*)castle + offCastleCoins)) : -1;
    int curBanker = (banker && IsUnityObjectAlive(banker) && offBankerStashed)
        ? SanitizeVaultCoins(*(int*)((char*)banker + offBankerStashed)) : -1;
    int cur = (curCastle >= 0 && curBanker >= 0) ? ((curCastle > curBanker) ? curCastle : curBanker)
            : ((curCastle >= 0) ? curCastle : ((curBanker >= 0) ? curBanker : 0));
    int next = cur + amount;
    if (next > 5000000) next = 5000000;

    if (castle && IsActiveComponent(castle) && offCastleCoins) {
        *(int*)((char*)castle + offCastleCoins) = next;
        if (miCastleSetStash) {
            void* args[1] = { &next };
            il2cpp_runtime_invoke(miCastleSetStash, castle, args, nullptr);
        }
    }
    if (banker && IsUnityObjectAlive(banker) && offBankerStashed) {
        *(int*)((char*)banker + offBankerStashed) = next;
        if (miBankerSetStash) {
            void* args[1] = { &next };
            il2cpp_runtime_invoke(miBankerSetStash, banker, args, nullptr);
        }
    }
}

void DepositToBankVault(int amount) {
    if (amount <= 0) return;
    QueueAction([amount]() {
        EnsureAttached();
        if (!IsBankUnlocked()) {
            LogAction("BankVault", LogType::Error, "%s", TR_RAW("TOAST_BANK_LOCKED"));
            return;
        }
        EnsureWalletMethods();
        void* wallet = GetPlayerWallet();
        if (!wallet) {
            LogAction("BankVault", LogType::Error, "Failed: Player wallet instance not found");
            return;
        }
        int curCoins = ReadWalletCoins(wallet);
        if (curCoins <= 0) {
            LogAction("BankVault", LogType::Info, "%s", TR_RAW("TOAST_PURSE_EMPTY"));
            return;
        }
        int toDeposit = (amount > curCoins) ? curCoins : amount;

        typedef void (*t_RemoveCurrency)(void*, int, int, const void*);
        if (mi_RemoveCurrency) {
            ((t_RemoveCurrency)MethodPtr(mi_RemoveCurrency))(wallet, 0 /*Coins*/, toDeposit, mi_RemoveCurrency);
        } else if (mi_set_Coins) {
            typedef void (*t_set_Coins)(void*, int, const void*);
            ((t_set_Coins)MethodPtr(mi_set_Coins))(wallet, curCoins - toDeposit, mi_set_Coins);
        }

        AddCoinsToBankVaultDirect(toDeposit);
        int total = GetBankVaultCoins();
        LogAction("BankVault", LogType::Success, TR_RAW("TOAST_BANK_DEPOSIT_FMT"), toDeposit, total);
    });
}

void WithdrawFromBankVault(int amount) {
    if (amount <= 0) return;
    QueueAction([amount]() {
        EnsureAttached();
        if (!IsBankUnlocked()) {
            LogAction("BankVault", LogType::Error, "%s", TR_RAW("TOAST_BANK_LOCKED"));
            return;
        }
        void* k = GetKingdomSingleton();
        if (!k) {
            LogAction("BankVault", LogType::Error, "%s", TR_RAW("TOAST_BANK_EMPTY"));
            return;
        }
        size_t offCastle = 0, offBanker = 0, offCastleCoins = 0, offBankerStashed = 0;
        void *miCastleSetStash = nullptr, *miBankerSetStash = nullptr;
        EnsureBankFields(offCastle, offBanker, offCastleCoins, offBankerStashed, miCastleSetStash, miBankerSetStash);

        void* castle = offCastle ? *(void**)((char*)k + offCastle) : nullptr;
        void* banker = GetBankerComponent(k);

        int curCastle = (castle && IsActiveComponent(castle) && offCastleCoins)
            ? SanitizeVaultCoins(*(int*)((char*)castle + offCastleCoins)) : -1;
        int curBanker = (banker && IsUnityObjectAlive(banker) && offBankerStashed)
            ? SanitizeVaultCoins(*(int*)((char*)banker + offBankerStashed)) : -1;
        int cur = (curCastle >= 0 && curBanker >= 0) ? ((curCastle > curBanker) ? curCastle : curBanker)
                : ((curCastle >= 0) ? curCastle : ((curBanker >= 0) ? curBanker : 0));
        if (cur <= 0) {
            LogAction("BankVault", LogType::Info, "%s", TR_RAW("TOAST_BANK_EMPTY"));
            return;
        }

        int withdrawn = (cur >= amount) ? amount : cur;
        int rem = cur - withdrawn;

        if (castle && IsActiveComponent(castle) && offCastleCoins) {
            *(int*)((char*)castle + offCastleCoins) = rem;
            if (miCastleSetStash) {
                void* args[1] = { &rem };
                il2cpp_runtime_invoke(miCastleSetStash, castle, args, nullptr);
            }
        }
        if (banker && IsUnityObjectAlive(banker) && offBankerStashed) {
            *(int*)((char*)banker + offBankerStashed) = rem;
            if (miBankerSetStash) {
                void* args[1] = { &rem };
                il2cpp_runtime_invoke(miBankerSetStash, banker, args, nullptr);
            }
        }

        DoAddCoinsDirect(withdrawn);
        int remaining = GetBankVaultCoins();
        LogAction("BankVault", LogType::Success, TR_RAW("TOAST_BANK_WITHDRAW_FMT"), withdrawn, remaining);
    });
}

static void DoSweepGroundCoinsToBank(bool silent) {
    EnsureAttached();
    void* k = GetKingdomSingleton();
    if (!k) return;

    static void* s_cDropCur = nullptr;
    static void* s_typeDropCur = nullptr;
    static size_t s_offCurType = 0;
    static size_t s_offMoving = 0;
    static size_t s_offMoveTargetObj = 0;
    static size_t s_offDestroyAfterMove = 0;
    static void*  s_miGetPickedUp = nullptr;
    static size_t s_offFriendlyClaimer = 0;
    static size_t s_offEnemyClaimer = 0;
    static size_t s_offParentShopRef = 0;
    static void*  s_miPoolDespawn = nullptr;
    static bool s_inited = false;

    if (!s_inited) {
        s_cDropCur = FindClass("Assembly-CSharp", "", "DroppableCurrency");
        if (s_cDropCur) {
            s_typeDropCur = il2cpp_type_get_object(il2cpp_class_get_type(s_cDropCur));
            s_offCurType = FieldOffset(s_cDropCur, "_currencyType");
            s_offMoving = FieldOffset(s_cDropCur, "_moving");
            s_offMoveTargetObj = FieldOffset(s_cDropCur, "_moveTargetObject");
            s_offDestroyAfterMove = FieldOffset(s_cDropCur, "_destroyAfterMove");
        }
        void* cDrop = FindClass("Assembly-CSharp", "", "Droppable");
        if (cDrop) {
            s_miGetPickedUp = FindMethod(cDrop, "get_pickedUp", 0);
            s_offFriendlyClaimer = FieldOffset(cDrop, "friendlyClaimer");
            s_offEnemyClaimer = FieldOffset(cDrop, "enemyClaimer");
            s_offParentShopRef = FieldOffset(cDrop, "parentShopRef");
        }
        void* cPool = FindClass("Assembly-CSharp", "", "Pool");
        if (cPool) {
            s_miPoolDespawn = FindMethod(cPool, "DespawnOrDestroy", 2);
        }
        s_inited = true;
    }

    // Seed DroppableCurrency set once per Kingdom (OnEnable/OnDisable hooks maintain it live) or on manual sweep
    DWORD now = GetTickCount();
    if ((!silent || k != s_coinSeededKingdom) && s_typeDropCur && fn_FindAll) {
        s_coinSeededKingdom = k;
        void* arr = fn_FindAll(s_typeDropCur, mi_FindAll);
        if (arr) {
            unsigned cnt = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            AcquireSRWLockExclusive(&s_coinCacheLock);
            for (unsigned i = 0; i < cnt; i++) {
                if (items[i] && IsUnityObjectAlive(items[i])) {
                    s_liveDroppableCurrencies.insert(items[i]);
                }
            }
            ReleaseSRWLockExclusive(&s_coinCacheLock);
        }
    }

    std::vector<void*> coinsToCheck;
    AcquireSRWLockExclusive(&s_coinCacheLock);
    for (auto it = s_liveDroppableCurrencies.begin(); it != s_liveDroppableCurrencies.end(); ) {
        if (!*it || !IsUnityObjectAlive(*it)) {
            it = s_liveDroppableCurrencies.erase(it);
            continue;
        }
        coinsToCheck.push_back(*it);
        ++it;
    }
    ReleaseSRWLockExclusive(&s_coinCacheLock);

    // Track ground settling time for automatic sweep
    static std::unordered_map<void*, DWORD> s_groundCoinRestMap;
    if (s_groundCoinRestMap.size() > 512) {
        s_groundCoinRestMap.clear();
    }

    int swept = 0;
    for (void* dc : coinsToCheck) {
        if (!dc || !IsUnityObjectAlive(dc)) continue;
        void* go = fn_get_gameObject ? fn_get_gameObject(dc, mi_get_gameObject) : nullptr;
        if (!go || !IsUnityObjectAlive(go)) continue;
        if (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier)) continue;

        // Only sweep Coins (CurrencyType == 0), never Gems!
        if (s_offCurType && *(int*)((char*)dc + s_offCurType) != 0) continue;

        // Skip coins claimed by friendly or enemy units (peasants, beggars, builders, greed)
        if (s_offFriendlyClaimer) {
            void* friendly = *(void**)((char*)dc + s_offFriendlyClaimer);
            if (friendly && IsUnityObjectAlive(friendly)) {
                s_groundCoinRestMap.erase(dc);
                continue;
            }
        }
        if (s_offEnemyClaimer) {
            void* enemy = *(void**)((char*)dc + s_offEnemyClaimer);
            if (enemy && IsUnityObjectAlive(enemy)) {
                s_groundCoinRestMap.erase(dc);
                continue;
            }
        }

        // Skip coins resting on or attached to shop racks/stands
        if (s_offParentShopRef) {
            void* shop = *(void**)((char*)dc + s_offParentShopRef);
            if (shop && IsUnityObjectAlive(shop)) {
                s_groundCoinRestMap.erase(dc);
                continue;
            }
        }

        // Skip coins actively flying towards a target (e.g. paying into walls, towers, boat, tool stations)
        if (s_offMoveTargetObj) {
            void* tgt = *(void**)((char*)dc + s_offMoveTargetObj);
            if (tgt && IsUnityObjectAlive(tgt)) {
                s_groundCoinRestMap.erase(dc);
                continue;
            }
        }

        // Skip coins marked destroy-after-move (standard payable payment behavior)
        if (s_offDestroyAfterMove && *(bool*)((char*)dc + s_offDestroyAfterMove)) {
            s_groundCoinRestMap.erase(dc);
            continue;
        }

        // Skip moving / ballistic flight coins
        if (s_offMoving && *(bool*)((char*)dc + s_offMoving)) {
            s_groundCoinRestMap.erase(dc);
            continue;
        }

        // Check if already picked up via get_pickedUp method (direct MethodPtr, zero GC boxing)
        if (s_miGetPickedUp) {
            typedef bool (*t_GetPickedUp)(void*, const void*);
            t_GetPickedUp fnPickedUp = (t_GetPickedUp)MethodPtr(s_miGetPickedUp);
            if (fnPickedUp && fnPickedUp(dc, s_miGetPickedUp)) {
                s_groundCoinRestMap.erase(dc);
                continue;
            }
        }

        // For automatic silent sweep: require the coin to have rested peacefully on the ground for at least 2.0s
        if (silent) {
            auto itRest = s_groundCoinRestMap.find(dc);
            if (itRest == s_groundCoinRestMap.end()) {
                s_groundCoinRestMap[dc] = now;
                continue;
            }
            if (now - itRest->second < 2000) {
                continue;
            }
        }

        // Despawn coin back into pool cleanly
        bool despawned = false;
        if (s_miPoolDespawn) {
            float zeroDelay = 0.0f;
            void* pArgs[2] = { go, &zeroDelay };
            void* exc = nullptr;
            il2cpp_runtime_invoke(s_miPoolDespawn, nullptr, pArgs, &exc);
            if (!exc) despawned = true;
        }

        if (despawned) {
            s_groundCoinRestMap.erase(dc);
            swept++;
        }
    }

    if (swept > 0) {
        AddCoinsToBankVaultDirect(swept);
        if (!silent) {
            int total = GetBankVaultCoins();
            LogAction("BankVault", LogType::Success, TR_RAW("TOAST_SWEEP_FMT"), swept, total);
        }
    } else if (!silent) {
        LogAction("BankVault", LogType::Info, "%s", TR_RAW("TOAST_SWEEP_NONE"));
    }
}

void SweepGroundCoinsToBank(bool silent) {
    if (silent) {
        if (!IsBankUnlocked()) return;
        DoSweepGroundCoinsToBank(true);
    } else {
        QueueAction([]() {
            EnsureAttached();
            if (!IsBankUnlocked()) {
                LogAction("BankVault", LogType::Error, "%s", TR_RAW("TOAST_BANK_LOCKED"));
                return;
            }
            DoSweepGroundCoinsToBank(false);
        });
    }
}

void TransferKnightSquad(int fromSide, int toSide) {
    QueueAction([fromSide, toSide]() {
        EnsureAttached();
        void* k = GetKingdomSingleton();
        if (!k) return;

        g_activeKnightSide = toSide;

        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        void* cKnight = FindClass("Assembly-CSharp", "", "Knight");
        void* cArcher = FindClass("Assembly-CSharp", "", "Archer");
        void* cStateMachine = FindClass("Assembly-CSharp", "", "StateMachine");
        if (!cKingdom || !cKnight) return;

        size_t offKnights = FieldOffset(cKingdom, "_knights");
        if (!offKnights) offKnights = FieldOffset(cKingdom, "knights");
        void* miGetSide = FindMethod(cKnight, "get_side", 0);
        void* miSetSide = FindMethod(cKnight, "set_side", 1);
        if (!offKnights || !miGetSide || !miSetSide) return;

        size_t offArchers = FieldOffset(cKnight, "_archers");
        size_t offRetWall = FieldOffset(cKnight, "returnToWallTime");
        size_t offFsm = FieldOffset(cKnight, "_fsm");

        void* fGoToWall = FindField(cKnight, "GoToWall");
        int stateGoToWall = 1;
        if (fGoToWall && il2cpp_field_static_get_value) {
            il2cpp_field_static_get_value(fGoToWall, &stateGoToWall);
        }

        void* miSetGuardSide = cArcher ? FindMethod(cArcher, "SetGuardSide", 2) : nullptr;
        void* miGoToState = cStateMachine ? FindMethod(cStateMachine, "GoToState", 1) : nullptr;
        void* miRankKnights = FindMethod(cKingdom, "RankKnights", 0);

        void* hs = *(void**)((char*)k + offKnights);
        if (!hs) return;
        void* hsKlass = *(void**)hs;
        size_t offSlots = FieldOffset(hsKlass, "m_slots");
        if (!offSlots) offSlots = FieldOffset(hsKlass, "_slots");
        size_t offLast = FieldOffset(hsKlass, "m_lastIndex");
        if (!offLast) offLast = FieldOffset(hsKlass, "_lastIndex");

        int transferred = 0;
        if (offSlots && offLast) {
            void* slotsArr = *(void**)((char*)hs + offSlots);
            int lastIdx = *(int*)((char*)hs + offLast);
            if (slotsArr && lastIdx > 0) {
                char* baseSlots = (char*)slotsArr + 0x20;
                for (int s = 0; s < lastIdx; ++s) {
                    char* slot = baseSlots + s * 16;
                    if (*(int*)(slot + 0) < 0) continue;
                    void* knight = *(void**)(slot + 8);
                    if (!knight || !IsUnityObjectAlive(knight)) continue;

                    typedef int (*t_getSide)(void*, const void*);
                    int curSide = ((t_getSide)MethodPtr(miGetSide))(knight, miGetSide);
                    if (curSide == fromSide) {
                        int target = toSide;
                        void* args[1] = { &target };
                        void* exc = nullptr;
                        il2cpp_runtime_invoke(miSetSide, knight, args, &exc);
                        if (!exc) {
                            if (offRetWall)  *(float*)((char*)knight + offRetWall) = 0.0f;

                            // Update guard side for all squad archers
                            if (offArchers && miSetGuardSide) {
                                void* archerHs = *(void**)((char*)knight + offArchers);
                                if (archerHs) {
                                    void* aKlass = *(void**)archerHs;
                                    size_t aOffSlots = FieldOffset(aKlass, "m_slots");
                                    if (!aOffSlots) aOffSlots = FieldOffset(aKlass, "_slots");
                                    size_t aOffLast = FieldOffset(aKlass, "m_lastIndex");
                                    if (!aOffLast) aOffLast = FieldOffset(aKlass, "_lastIndex");
                                    if (aOffSlots && aOffLast) {
                                        void* aSlotsArr = *(void**)((char*)archerHs + aOffSlots);
                                        int aLastIdx = *(int*)((char*)archerHs + aOffLast);
                                        if (aSlotsArr && aLastIdx > 0) {
                                            char* aBase = (char*)aSlotsArr + 0x20;
                                            for (int as = 0; as < aLastIdx; ++as) {
                                                char* aSlot = aBase + as * 16;
                                                if (*(int*)(aSlot + 0) < 0) continue;
                                                void* archer = *(void**)(aSlot + 8);
                                                if (!archer || !IsUnityObjectAlive(archer)) continue;
                                                int depth = 0;
                                                void* gArgs[2] = { &target, &depth };
                                                il2cpp_runtime_invoke(miSetGuardSide, archer, gArgs, nullptr);
                                            }
                                        }
                                    }
                                }
                            }

                            // Trigger knight's FSM to march to the new wall
                            if (offFsm && miGoToState) {
                                void* fsm = *(void**)((char*)knight + offFsm);
                                if (fsm) {
                                    void* fArgs[1] = { &stateGoToWall };
                                    il2cpp_runtime_invoke(miGoToState, fsm, fArgs, nullptr);
                                }
                            }

                            transferred++;
                        }
                    }
                }
            }
        }

        if (transferred > 0 && miRankKnights) {
            il2cpp_runtime_invoke(miRankKnights, k, nullptr, nullptr);
        }

        if (transferred > 0) {
            const char* dirName = (toSide < 0) ? TR_RAW("MAP_DIR_WEST") : TR_RAW("MAP_DIR_EAST");
            LogAction("SquadTransfer", LogType::Success, TR_RAW("TOAST_SQUAD_FMT"), transferred, dirName);
        } else {
            LogAction("SquadTransfer", LogType::Info, "%s", TR_RAW("TOAST_SQUAD_NONE"));
        }
    });
}

static void UpdateAutoRepairWalls() {
    if (g_isExiting || !g_isGamePlaying || !g_config.autoRepairWalls || g_config.indestructibleWalls) return;
    static DWORD s_lastWallRepairTick = 0;
    DWORD now = GetTickCount();
    if (now - s_lastWallRepairTick < 2000) return;
    s_lastWallRepairTick = now;

    void* k = GetKingdomSingleton();
    if (!IsUnityObjectAlive(k)) return;

    static size_t s_offWalls = 0;
    static size_t s_offWallDmg = 0;
    static size_t s_offFullRep = 0;
    static size_t s_offDestHandled = 0;
    static size_t s_offDmgHp = 0;
    static size_t s_offDmgInitHp = 0;
    static void*  s_miGetMaxHp = nullptr;
    static void*  s_miUpdateGfx = nullptr;
    static void*  s_miSetHp = nullptr;
    static bool   s_wallRepInited = false;
    if (!s_wallRepInited) {
        void* cK = FindClass("Assembly-CSharp", "", "Kingdom");
        if (cK) {
            s_offWalls = FieldOffset(cK, "_walls");
            if (!s_offWalls) s_offWalls = FieldOffset(cK, "walls");
        }
        void* cW = FindClass("Assembly-CSharp", "", "Wall");
        if (cW) {
            s_offWallDmg     = FieldOffset(cW, "_damageable");
            s_offFullRep     = FieldOffset(cW, "fullyRepaired");
            s_offDestHandled = FieldOffset(cW, "destructionHandled");
            s_miGetMaxHp     = FindMethod(cW, "GetTotalMaxHitPoints", 0);
            s_miUpdateGfx    = FindMethod(cW, "UpdateGraphics", 0);
        }
        void* cD = FindClass("Assembly-CSharp", "", "Damageable");
        if (cD) {
            s_offDmgHp     = FieldOffset(cD, "_hitPoints");
            if (!s_offDmgHp) s_offDmgHp = FieldOffset(cD, "hitPoints");
            s_offDmgInitHp = FieldOffset(cD, "initialHitPoints");
            s_miSetHp      = FindMethod(cD, "set_hitPoints", 1);
        }
        s_wallRepInited = true;
    }
    if (!s_offWalls || !s_offWallDmg || !s_offDmgHp) return;

    void* wallCol = *(void**)((char*)k + s_offWalls);
    if (!IsValidUserPointer(wallCol)) return;

    typedef int  (*t_GetMaxHp)(void*, const void*);
    typedef void (*t_SetHp)(void*, int, const void*);
    typedef void (*t_UpdateGfx)(void*, const void*);
    t_GetMaxHp  fnGetMaxHp  = s_miGetMaxHp  ? (t_GetMaxHp)MethodPtr(s_miGetMaxHp)   : nullptr;
    t_SetHp     fnSetHp     = s_miSetHp     ? (t_SetHp)MethodPtr(s_miSetHp)         : nullptr;
    t_UpdateGfx fnUpdateGfx = s_miUpdateGfx ? (t_UpdateGfx)MethodPtr(s_miUpdateGfx) : nullptr;

    auto TryRepairWall = [&](void* w) {
        if (!IsUnityObjectAlive(w)) return;
        if (s_offDestHandled && *(bool*)((char*)w + s_offDestHandled)) return;
        void* dmg = *(void**)((char*)w + s_offWallDmg);
        if (!IsUnityObjectAlive(dmg)) return;
        int curHp = *(int*)((char*)dmg + s_offDmgHp);
        int maxHp = fnGetMaxHp ? fnGetMaxHp(w, s_miGetMaxHp) : (s_offDmgInitHp ? *(int*)((char*)dmg + s_offDmgInitHp) : 0);
        if (maxHp <= 0 && s_offDmgInitHp) maxHp = *(int*)((char*)dmg + s_offDmgInitHp);
        if (curHp > 0 && maxHp > 0 && curHp < maxHp) {
            if (fnSetHp) fnSetHp(dmg, maxHp, s_miSetHp);
            else *(int*)((char*)dmg + s_offDmgHp) = maxHp;
            if (s_offFullRep) *(bool*)((char*)w + s_offFullRep) = true;
            if (fnUpdateGfx) fnUpdateGfx(w, s_miUpdateGfx);
        }
    };

    // Kingdom._walls is HashSet<Wall> (check _slots/_lastIndex) or List<Wall> (_items/_size)
    void* colKlass = *(void**)wallCol;
    static size_t s_offSlots = 0, s_offLastIdx = 0;
    static void*  s_cachedWallColKlass = nullptr;
    if (colKlass && colKlass != s_cachedWallColKlass) {
        s_cachedWallColKlass = colKlass;
        s_offSlots   = FieldOffset(colKlass, "_slots");
        if (!s_offSlots) s_offSlots = FieldOffset(colKlass, "m_slots");
        s_offLastIdx = FieldOffset(colKlass, "_lastIndex");
        if (!s_offLastIdx) s_offLastIdx = FieldOffset(colKlass, "m_lastIndex");
    }
    if (s_offSlots && s_offLastIdx) {
        void* slotsArr = *(void**)((char*)wallCol + s_offSlots);
        int lastIdx = *(int*)((char*)wallCol + s_offLastIdx);
        if (IsValidUserPointer(slotsArr) && lastIdx > 0 && lastIdx <= 2048) {
            size_t arrLen = *(size_t*)((char*)slotsArr + 0x18);
            if (lastIdx > (int)arrLen) lastIdx = (int)arrLen;
            char* base = (char*)slotsArr + 0x20;
            for (int i = 0; i < lastIdx; ++i) {
                char* slot = base + (i * 16);
                if (*(int*)(slot + 0) < 0) continue;
                TryRepairWall(*(void**)(slot + 8));
            }
        }
    } else {
        void* itemsArr = *(void**)((char*)wallCol + 0x10);
        int sz = *(int*)((char*)wallCol + 0x18);
        if (IsValidUserPointer(itemsArr) && sz > 0 && sz <= 512) {
            void** items = (void**)((char*)itemsArr + 0x20);
            for (int i = 0; i < sz; ++i) {
                TryRepairWall(items[i]);
            }
        }
    }
}

static void UpdateAutoPayShrines() {
    if (g_isExiting || !g_isGamePlaying || !g_config.autoPayShrines) return;
    static DWORD s_lastShrineTick = 0;
    DWORD now = GetTickCount();
    if (now - s_lastShrineTick < 1500) return;
    s_lastShrineTick = now;

    void* player = GetCurrentPlayer();
    if (!IsUnityObjectAlive(player) || !fn_FindAll || !mi_FindAll || !fn_get_transform || !fn_get_position) return;
    EnsureWalletMethods();
    void* wallet = GetPlayerWallet();
    if (!IsUnityObjectAlive(wallet)) return;

    static void*  s_typeStatue = nullptr;
    static void*  s_miStatueCanPay = nullptr;
    static void*  s_miStatuePay = nullptr;
    static void*  s_miGetPrice = nullptr;
    static size_t s_offCurrency = 0;
    static size_t s_offInteracting = 0;
    static bool   s_shrineInited = false;
    if (!s_shrineInited) {
        void* cStatue = FindClass("Assembly-CSharp", "", "Statue");
        if (cStatue) {
            s_typeStatue     = il2cpp_type_get_object(il2cpp_class_get_type(cStatue));
            s_miStatueCanPay = FindMethod(cStatue, "CanPay", 1);
            s_miStatuePay    = FindMethod(cStatue, "Pay", 0);
        }
        void* cPayable = FindClass("Assembly-CSharp", "", "Payable");
        if (cPayable) {
            s_miGetPrice     = FindMethod(cPayable, "GetPlayerPrice", 1);
            s_offCurrency    = FieldOffset(cPayable, "_currency");
            s_offInteracting = FieldOffset(cPayable, "_interactingPlayer");
            if (!s_miStatueCanPay) s_miStatueCanPay = FindMethod(cPayable, "CanPay", 1);
        }
        s_shrineInited = true;
    }
    if (!s_typeStatue || !s_miStatueCanPay || !s_miStatuePay || !s_miGetPrice) return;

    void* pTr = fn_get_transform(player, mi_get_transform);
    if (!IsUnityObjectAlive(pTr)) return;
    float playerX = fn_get_position(pTr, mi_get_position).x;

    // Cache Statue instances once per Kingdom (shrines never spawn mid-island; zero periodic FindAll!)
    static void* s_statueSeededKingdom = nullptr;
    static std::vector<void*> s_cachedStatues;
    void* curK = GetKingdomSingleton();
    if (curK != s_statueSeededKingdom) {
        s_statueSeededKingdom = curK;
        s_cachedStatues.clear();
        void* arr = fn_FindAll(s_typeStatue, mi_FindAll);
        if (arr) {
            unsigned n = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            s_cachedStatues.reserve(n);
            for (unsigned i = 0; i < n; ++i) {
                if (items[i] && IsUnityObjectAlive(items[i])) s_cachedStatues.push_back(items[i]);
            }
        }
    }

    for (void* st : s_cachedStatues) {
        if (!st || !IsUnityObjectAlive(st)) continue;
        // Only auto-pay Coin-cost shrines (_currency == 0), never auto-spend Gems!
        if (s_offCurrency && *(int*)((char*)st + s_offCurrency) != 0) continue;

        void* tr = fn_get_transform(st, mi_get_transform);
        if (!IsUnityObjectAlive(tr)) continue;
        float sx = fn_get_position(tr, mi_get_position).x;
        if (std::abs(sx - playerX) > 4.5f) continue;

        void* args[1] = { player };
        void* exc = nullptr;
        void* resCan = il2cpp_runtime_invoke(s_miStatueCanPay, st, args, &exc);
        if (exc || !resCan || !(*(bool*)((char*)resCan + 0x10))) continue;

        exc = nullptr;
        void* resPrice = il2cpp_runtime_invoke(s_miGetPrice, st, args, &exc);
        int price = (!exc && resPrice) ? *(int*)((char*)resPrice + 0x10) : 0;
        if (price < 0) price = 0;

        int curCoins = ReadWalletCoins(wallet);
        if (price > 0 && curCoins < price) continue;

        void* prevInteracting = nullptr;
        if (s_offInteracting) {
            prevInteracting = *(void**)((char*)st + s_offInteracting);
            *(void**)((char*)st + s_offInteracting) = player;
        }
        exc = nullptr;
        il2cpp_runtime_invoke(s_miStatuePay, st, nullptr, &exc);
        if (s_offInteracting) {
            *(void**)((char*)st + s_offInteracting) = prevInteracting;
        }
        if (!exc) {
            if (price > 0) RemoveWalletCoins(wallet, price);
            LogAction("Shrine", LogType::Success, "Auto-activated nearby Shrine (-%d coins)", price);
            break; // At most 1 shrine per tick
        }
    }
}

void RepairAllWalls() {
    QueueAction([]() {
        EnsureAttached();
        void* k = GetKingdomSingleton();
        if (!k) return;

        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        void* cWall = FindClass("Assembly-CSharp", "", "Wall");
        void* cDmg = FindClass("Assembly-CSharp", "", "Damageable");
        void* cWB = FindClass("Assembly-CSharp", "", "WorkableBuilding");
        if (!cKingdom || !cWall || !cDmg) return;

        size_t offWalls = FieldOffset(cKingdom, "_walls");
        if (!offWalls) offWalls = FieldOffset(cKingdom, "walls");
        size_t offDmg = FieldOffset(cWall, "_damageable");
        size_t offWB = FieldOffset(cWall, "_workableBuilding");
        size_t offFullRep = FieldOffset(cWall, "fullyRepaired");
        size_t offDestHandled = FieldOffset(cWall, "destructionHandled");
        void* miGetMaxHp = FindMethod(cWall, "GetTotalMaxHitPoints", 0);
        void* miUpdateGfx = FindMethod(cWall, "UpdateGraphics", 0);
        void* miSetHp = FindMethod(cDmg, "set_hitPoints", 1);
        size_t offInitHp = FieldOffset(cDmg, "initialHitPoints");
        void* miCompleteWB = cWB ? FindMethod(cWB, "CompleteConstruction", 0) : nullptr;

        std::vector<void*> walls;
        if (offWalls) {
            void* wallCol = *(void**)((char*)k + offWalls);
            if (wallCol) {
                // List<Wall>: 0x10 = _items, 0x18 = _size
                void* itemsArr = *(void**)((char*)wallCol + 0x10);
                int sz = *(int*)((char*)wallCol + 0x18);
                if (itemsArr && sz > 0 && sz < 500) {
                    void** items = (void**)((char*)itemsArr + 0x20);
                    for (int i = 0; i < sz; i++) {
                        if (items[i] && IsUnityObjectAlive(items[i])) walls.push_back(items[i]);
                    }
                }
            }
        }
        if (walls.empty() && fn_FindAll) {
            void* tWall = il2cpp_type_get_object(il2cpp_class_get_type(cWall));
            if (tWall) {
                void* arr = fn_FindAll(tWall, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; i++) {
                        if (items[i] && IsUnityObjectAlive(items[i])) walls.push_back(items[i]);
                    }
                }
            }
        }

        int repaired = 0;
        for (void* w : walls) {
            if (!w || !IsUnityObjectAlive(w)) continue;
            if (offWB && miCompleteWB) {
                void* wb = *(void**)((char*)w + offWB);
                if (wb && IsUnityObjectAlive(wb)) {
                    il2cpp_runtime_invoke(miCompleteWB, wb, nullptr, nullptr);
                }
            }
            int maxHp = 100;
            if (miGetMaxHp) {
                typedef int (*t_getMax)(void*, const void*);
                int m = ((t_getMax)MethodPtr(miGetMaxHp))(w, miGetMaxHp);
                if (m > 0) maxHp = m;
            }
            if (offDmg) {
                void* dmg = *(void**)((char*)w + offDmg);
                if (dmg && IsUnityObjectAlive(dmg)) {
                    if (maxHp <= 100 && offInitHp) {
                        int initHp = *(int*)((char*)dmg + offInitHp);
                        if (initHp > maxHp) maxHp = initHp;
                    }
                    if (miSetHp) {
                        void* args[1] = { &maxHp };
                        il2cpp_runtime_invoke(miSetHp, dmg, args, nullptr);
                    }
                }
            }
            if (offFullRep) *(bool*)((char*)w + offFullRep) = true;
            if (offDestHandled) *(bool*)((char*)w + offDestHandled) = false;
            if (miUpdateGfx) {
                il2cpp_runtime_invoke(miUpdateGfx, w, nullptr, nullptr);
            }
            repaired++;
        }

        LogAction("RepairWalls", LogType::Success, TR_RAW("TOAST_WALLS_FMT"), repaired);
    });
}

void CompleteAndLaunchBoat() {
    QueueAction([]() {
        EnsureAttached();
        void* k = GetKingdomSingleton();
        if (!k) {
            LogAction("Boat", LogType::Info, "%s", TR_RAW("TOAST_BOAT_NONE"));
            return;
        }

        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        void* cWharf = FindClass("Assembly-CSharp", "", "Wharf");
        void* cBSP = FindClass("Assembly-CSharp", "", "BoatSailPosition");
        void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
        void* mi_SetActive = cGO ? FindMethod(cGO, "SetActive", 1) : nullptr;

        auto ActivateCompGO = [&](void* comp) {
            if (!comp || !IsUnityObjectAlive(comp) || !fn_get_gameObject || !mi_SetActive) return;
            void* go = fn_get_gameObject(comp, mi_get_gameObject);
            if (go && IsUnityObjectAlive(go)) {
                bool act = true;
                void* args[1] = { &act };
                il2cpp_runtime_invoke(mi_SetActive, go, args, nullptr);
            }
        };

        auto SafeGetObjectName = [](void* obj) -> std::string {
            if (!obj || !IsUnityObjectAlive(obj)) return "";
            static void* cObj = nullptr;
            static void* mi_getName = nullptr;
            if (!cObj) {
                cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
                if (cObj) mi_getName = FindMethod(cObj, "get_name", 0);
            }
            if (!mi_getName) return "";
            void* strObj = il2cpp_runtime_invoke(mi_getName, obj, nullptr, nullptr);
            if (!strObj) return "";
            int len = *(int*)((char*)strObj + 0x10);
            if (len <= 0 || len > 256) return "";
            const wchar_t* wchars = (const wchar_t*)((char*)strObj + 0x14);
            std::wstring ws(wchars, len);
            std::string s(ws.begin(), ws.end());
            std::transform(s.begin(), s.end(), s.begin(), ::tolower);
            return s;
        };

        // 1. Locate BoatSailPosition from Kingdom
        size_t offBSP = cKingdom ? FieldOffset(cKingdom, "boatSailPosition") : 0;
        void* bsp = (offBSP && k) ? *(void**)((char*)k + offBSP) : nullptr;
        if (!bsp && cBSP && fn_FindAll) {
            void* tBSP = il2cpp_type_get_object(il2cpp_class_get_type(cBSP));
            if (tBSP) {
                void* arr = fn_FindAll(tBSP, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        if (items[i] && IsUnityObjectAlive(items[i])) {
                            bsp = items[i];
                            break;
                        }
                    }
                }
            }
        }
        if (bsp) ActivateCompGO(bsp);

        // 2. Locate Wharf from BoatSailPosition, Kingdom, or Scene
        void* wharf = nullptr;
        if (bsp && cBSP) {
            size_t offWharfOnBSP = FieldOffset(cBSP, "wharf");
            if (offWharfOnBSP) wharf = *(void**)((char*)bsp + offWharfOnBSP);
        }
        if (!wharf && cKingdom) {
            size_t offWharf = FieldOffset(cKingdom, "wharf");
            if (!offWharf) offWharf = FieldOffset(cKingdom, "<wharf>k__BackingField");
            if (offWharf) wharf = *(void**)((char*)k + offWharf);
        }

        // If wharf not active or found via fields, scan scene
        if (cWharf && fn_FindAll) {
            void* tWharf = il2cpp_type_get_object(il2cpp_class_get_type(cWharf));
            if (tWharf) {
                void* arr = fn_FindAll(tWharf, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        if (items[i] && IsUnityObjectAlive(items[i])) {
                            wharf = items[i];
                            break;
                        }
                    }
                }
            }
        }
        if (wharf) ActivateCompGO(wharf);

        // 3. Only if Wharf is not yet present, fund unbuilt Shipwreck (PayableBoat, WreckPlaceholder, PayableUpgrade, Payable)
        if (!wharf || !IsUnityObjectAlive(wharf)) {
            void* cPayable = FindClass("Assembly-CSharp", "", "Payable");
            void* cPayableUpgrade = FindClass("Assembly-CSharp", "", "PayableUpgrade");

            void* mi_Pay = cPayable ? FindMethod(cPayable, "Pay", 0) : nullptr;
            void* mi_UpgradeNow = cPayableUpgrade ? FindMethod(cPayableUpgrade, "UpgradeNow", 0) : nullptr;

            // Auto-pay and trigger shipwreck placeholder
            auto TryFundWreck = [&](void* comp) {
                if (!comp || !IsUnityObjectAlive(comp)) return;
                ActivateCompGO(comp);

                // If it has UpgradeNow, call it
                if (cPayableUpgrade && mi_UpgradeNow) {
                    void* tPU = il2cpp_type_get_object(il2cpp_class_get_type(cPayableUpgrade));
                    void* go = fn_get_gameObject ? fn_get_gameObject(comp, mi_get_gameObject) : nullptr;
                    if (go && tPU && fn_GetComponent) {
                        void* pu = fn_GetComponent(go, tPU, mi_GetComponent);
                        if (pu && IsUnityObjectAlive(pu)) {
                            void* exc = nullptr;
                            il2cpp_runtime_invoke(mi_UpgradeNow, pu, nullptr, &exc);
                        }
                    }
                }

                // Pay off coin price (10 coins for initial shipwreck)
                if (mi_Pay) {
                    for (int p = 0; p < 15; ++p) {
                        void* exc = nullptr;
                        il2cpp_runtime_invoke(mi_Pay, comp, nullptr, &exc);
                        if (exc) break;
                    }
                }
            };

            // Check Kingdom.wreckPlaceholder
            size_t offWreck = cKingdom ? FieldOffset(cKingdom, "wreckPlaceholder") : 0;
            void* wp = (offWreck && k) ? *(void**)((char*)k + offWreck) : nullptr;
            if (wp) TryFundWreck(wp);

            // Scan Payable components in scene if wharf is still missing
            // IMPORTANT: Exclude BoatSailPosition (and any PayableUpgrade on its GameObject — upgrading the wooden
            // dock early causes Castle6's CatchupToLevel to NRE before SetupShieldShops(), skipping all 4 Knights!),
            // BoatSummoningBell, and PayableBoat so Knight recruitment & boarding stay intact!
            if (cPayable && fn_FindAll) {
                void* cBell = FindClass("Assembly-CSharp", "", "BoatSummoningBell");
                void* cPayableBoat = FindClass("Assembly-CSharp", "", "PayableBoat");
                void* tBSP = cBSP ? il2cpp_type_get_object(il2cpp_class_get_type(cBSP)) : nullptr;
                void* tBell = cBell ? il2cpp_type_get_object(il2cpp_class_get_type(cBell)) : nullptr;
                void* bspGO = (bsp && IsUnityObjectAlive(bsp) && fn_get_gameObject) ? fn_get_gameObject(bsp, mi_get_gameObject) : nullptr;
                void* tPayable = il2cpp_type_get_object(il2cpp_class_get_type(cPayable));
                if (tPayable) {
                    void* arr = fn_FindAll(tPayable, mi_FindAll);
                    if (arr) {
                        unsigned n = il2cpp_array_length(arr);
                        void** items = (void**)((char*)arr + 0x20);
                        for (unsigned i = 0; i < n; ++i) {
                            void* item = items[i];
                            if (!item || !IsUnityObjectAlive(item)) continue;
                            void* itemKlass = *(void**)item;
                            if (itemKlass && (itemKlass == cBSP || itemKlass == cBell || itemKlass == cPayableBoat)) continue;
                            void* go = fn_get_gameObject ? fn_get_gameObject(item, mi_get_gameObject) : nullptr;
                            if (go && bspGO && go == bspGO) continue;
                            if (go && fn_GetComponent) {
                                if (tBSP && fn_GetComponent(go, tBSP, mi_GetComponent)) continue;
                                if (tBell && fn_GetComponent(go, tBell, mi_GetComponent)) continue;
                            }
                            std::string goName = SafeGetObjectName(go);
                            if (goName.find("sail") != std::string::npos || goName.find("bell") != std::string::npos ||
                                goName.find("dock") != std::string::npos || goName.find("pier") != std::string::npos) continue;
                            if (goName.find("wreck") != std::string::npos ||
                                goName.find("wharf") != std::string::npos ||
                                goName.find("ship") != std::string::npos) {
                                TryFundWreck(item);
                            }
                        }
                    }
                }
            }

            // Re-check Wharf from bsp or scene before spawning a new boat
            if (bsp && cBSP) {
                size_t offWharfOnBSP = FieldOffset(cBSP, "wharf");
                if (offWharfOnBSP) wharf = *(void**)((char*)bsp + offWharfOnBSP);
            }
            if ((!wharf || !IsUnityObjectAlive(wharf)) && cWharf && fn_FindAll) {
                void* tWharf = il2cpp_type_get_object(il2cpp_class_get_type(cWharf));
                if (tWharf) {
                    void* arr = fn_FindAll(tWharf, mi_FindAll);
                    if (arr) {
                        unsigned n = il2cpp_array_length(arr);
                        void** items = (void**)((char*)arr + 0x20);
                        for (unsigned i = 0; i < n; ++i) {
                            if (items[i] && IsUnityObjectAlive(items[i])) {
                                wharf = items[i];
                                break;
                            }
                        }
                    }
                }
            }

            // Only if bsp exists AND wharf is still null, invoke SpawnBoat on bsp
            if ((!wharf || !IsUnityObjectAlive(wharf)) && bsp && cBSP) {
                void* mi_SpawnBoat = FindMethod(cBSP, "SpawnBoat", 0);
                if (mi_SpawnBoat) {
                    void* exc = nullptr;
                    il2cpp_runtime_invoke(mi_SpawnBoat, bsp, nullptr, &exc);
                }
                size_t offWharfOnBSP = FieldOffset(cBSP, "wharf");
                if (offWharfOnBSP) wharf = *(void**)((char*)bsp + offWharfOnBSP);
            }

            // Re-check Wharf in scene
            if ((!wharf || !IsUnityObjectAlive(wharf)) && cWharf && fn_FindAll) {
                void* tWharf = il2cpp_type_get_object(il2cpp_class_get_type(cWharf));
                if (tWharf) {
                    void* arr = fn_FindAll(tWharf, mi_FindAll);
                    if (arr) {
                        unsigned n = il2cpp_array_length(arr);
                        void** items = (void**)((char*)arr + 0x20);
                        for (unsigned i = 0; i < n; ++i) {
                            if (items[i] && IsUnityObjectAlive(items[i])) {
                                wharf = items[i];
                                break;
                            }
                        }
                    }
                }
            }
        }

        if (!wharf || !IsUnityObjectAlive(wharf)) {
            LogAction("Boat", LogType::Info, "%s", TR_RAW("TOAST_BOAT_NONE"));
            return;
        }

        ActivateCompGO(wharf);

        size_t offLaunched = FieldOffset(cWharf, "_boatLaunched");
        if (offLaunched && *(bool*)((char*)wharf + offLaunched)) {
            LogAction("Boat", LogType::Info, "%s", TR_RAW("TOAST_BOAT_ALREADY"));
            return;
        }

        // Assemble and launch the boat
        void* miWharfPay = FindMethod(cWharf, "Pay", 0);
        void* miStackPart = FindMethod(cWharf, "StackPart", 0);
        void* miPlacePart = FindMethod(cWharf, "PlacePart", 0);
        void* miLaunchBoat = FindMethod(cWharf, "LaunchBoat", 0);
        void* miFakeLaunchBoat = FindMethod(cWharf, "FakeLaunchBoat", 0);
        size_t offAllParts = FieldOffset(cWharf, "_allParts");
        size_t offAvailParts = FieldOffset(cWharf, "_availableParts");
        size_t offStackedParts = FieldOffset(cWharf, "_stackedParts");

        int totalParts = 35;
        if (offAllParts) {
            void* allList = *(void**)((char*)wharf + offAllParts);
            if (allList) {
                int sz = *(int*)((char*)allList + 0x18);
                if (sz > 0) totalParts = sz;
            }
        }

        // 1. Pay all boat parts
        if (miWharfPay) {
            for (int p = 0; p < totalParts + 10; ++p) {
                void* exc = nullptr;
                il2cpp_runtime_invoke(miWharfPay, wharf, nullptr, &exc);
                if (exc) break;
            }
        }

        // 2. Stack all available parts
        if (miStackPart && offAvailParts) {
            for (int guard = 0; guard < 200; ++guard) {
                void* availList = *(void**)((char*)wharf + offAvailParts);
                if (!availList) break;
                int sz = *(int*)((char*)availList + 0x18);
                if (sz <= 0) break;
                void* exc = nullptr;
                il2cpp_runtime_invoke(miStackPart, wharf, nullptr, &exc);
                if (exc) break;
            }
        }

        // 3. Place all stacked parts
        if (miPlacePart && offStackedParts) {
            for (int guard = 0; guard < 200; ++guard) {
                void* stackedList = *(void**)((char*)wharf + offStackedParts);
                if (!stackedList) break;
                int sz = *(int*)((char*)stackedList + 0x18);
                if (sz <= 0) break;
                void* exc = nullptr;
                il2cpp_runtime_invoke(miPlacePart, wharf, nullptr, &exc);
                if (exc) break;
            }
        }

        // 4. Launch into water
        if (offLaunched && !*(bool*)((char*)wharf + offLaunched)) {
            if (miLaunchBoat) {
                void* exc = nullptr;
                il2cpp_runtime_invoke(miLaunchBoat, wharf, nullptr, &exc);
            }
            if (!*(bool*)((char*)wharf + offLaunched) && miFakeLaunchBoat) {
                void* exc = nullptr;
                il2cpp_runtime_invoke(miFakeLaunchBoat, wharf, nullptr, &exc);
            }
        }

        extern void InvalidateMapPois();
        InvalidateMapPois();
        LogAction("Boat", LogType::Success, "%s", TR_RAW("TOAST_BOAT_DONE"));
    });
}

void ClearForestNearWalls() {
    static DWORD s_lastForestClearTick = 0;
    DWORD nowClick = GetTickCount();
    if (nowClick - s_lastForestClearTick < 800) {
        return;
    }
    s_lastForestClearTick = nowClick;

    QueueAction([]() {
        EnsureAttached();
        if (!fn_FindAll || !fn_get_transform || !fn_get_position) return;

        void* cTree = FindClass("Assembly-CSharp", "", "WorkableTree");
        void* cWall = FindClass("Assembly-CSharp", "", "Wall");
        void* cCamp = FindClass("Assembly-CSharp", "", "BeggarCamp");
        void* cMerchantSpawner = FindClass("Assembly-CSharp", "", "MerchantSpawner");
        if (!cTree || !cWall) return;

        auto GetObjectX = [&](void* comp) -> float {
            if (!comp || !IsUnityObjectAlive(comp)) return 0.0f;
            void* tr = fn_get_transform(comp, mi_get_transform);
            if (!tr) return 0.0f;
            return fn_get_position(tr, mi_get_position).x;
        };

        // 1. Resolve true Kingdom center (Castle first, then campfire fallback) for West vs East frontiers
        float centerCastleX = 0.0f;
        bool hasCenter = false;
        void* k = GetKingdomSingleton();
        if (k) {
            static void* cKingdom = nullptr;
            if (!cKingdom) cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
            if (cKingdom) {
                static size_t s_offCastle = 0;
                if (!s_offCastle) {
                    s_offCastle = FieldOffset(cKingdom, "<castle>k__BackingField");
                    if (!s_offCastle) s_offCastle = FieldOffset(cKingdom, "castle");
                }
                if (s_offCastle) {
                    void* castle = *(void**)((char*)k + s_offCastle);
                    if (castle && IsActiveComponent(castle)) {
                        centerCastleX = GetObjectX(castle);
                        hasCenter = true;
                    }
                }
                if (!hasCenter) {
                    static size_t s_off_kCamp = 0;
                    if (!s_off_kCamp) {
                        s_off_kCamp = FieldOffset(cKingdom, "campfirePosition");
                        if (!s_off_kCamp) s_off_kCamp = FieldOffset(cKingdom, "<campfirePosition>k__BackingField");
                        if (!s_off_kCamp) s_off_kCamp = FieldOffset(cKingdom, "_campfireWorldPosition");
                    }
                    if (s_off_kCamp) {
                        float kCampX = *(float*)((char*)k + s_off_kCamp);
                        if (kCampX == kCampX && kCampX > -2500.0f && kCampX < 2500.0f) {
                            centerCastleX = kCampX;
                        }
                    }
                }
            }
        }

        // 2. Find outermost edge walls (outermost standing wall West and East of center)
        float leftWallX = 1e9f, rightWallX = -1e9f;
        bool hasLeft = false, hasRight = false;

        void* tWall = il2cpp_type_get_object(il2cpp_class_get_type(cWall));
        if (tWall && fn_FindAll) {
            void* wArr = fn_FindAll(tWall, mi_FindAll);
            if (wArr) {
                unsigned wn = il2cpp_array_length(wArr);
                void** wItems = (void**)((char*)wArr + 0x20);
                for (unsigned i = 0; i < wn; i++) {
                    if (!wItems[i] || !IsActiveComponent(wItems[i])) continue;
                    float wx = GetObjectX(wItems[i]);
                    if (wx < centerCastleX - 2.0f) {
                        if (!hasLeft || wx < leftWallX) {
                            leftWallX = wx;
                            hasLeft = true;
                        }
                    } else if (wx > centerCastleX + 2.0f) {
                        if (!hasRight || wx > rightWallX) {
                            rightWallX = wx;
                            hasRight = true;
                        }
                    }
                }
            }
        }

        // Rule: Only clear trees if standing outer walls are present
        if (!hasLeft && !hasRight) {
            LogAction("ClearForest", LogType::Info, "%s", TR_RAW("TOAST_FOREST_NOWALL"));
            return;
        }

        // 3. Optionally protect BeggarCamp and/or MerchantSpawner ONLY (never Hermit Cabin) with tight 6.5f buffer
        std::vector<float> protectedX;
        if (g_config.protectCampsWhenClearing || g_config.protectMerchantCamp) {
            auto CollectProtected = [&](void* klass) {
                if (!klass) return;
                void* tObj = il2cpp_type_get_object(il2cpp_class_get_type(klass));
                if (!tObj) return;
                void* arr = fn_FindAll(tObj, mi_FindAll);
                if (!arr) return;
                unsigned n = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < n; i++) {
                    if (items[i] && IsActiveComponent(items[i])) {
                        protectedX.push_back(GetObjectX(items[i]));
                    }
                }
            };
            if (g_config.protectCampsWhenClearing) CollectProtected(cCamp);
            if (g_config.protectMerchantCamp)      CollectProtected(cMerchantSpawner);
        }

        // 4. Collect eligible trees independently for BOTH West and East walls, sorted outward from wall border
        size_t offChopped = FieldOffset(cTree, "_chopped");
        size_t offAnimator = FieldOffset(cTree, "_animator");
        if (!offAnimator) offAnimator = FieldOffset(cTree, "animator");
        void* miCollapse = FindMethod(cTree, "CollapseTree", 1);
        if (!miCollapse) return;

        struct TreeCandidate { void* ptr; float x; };
        std::vector<TreeCandidate> leftTrees;
        std::vector<TreeCandidate> rightTrees;
        int skippedProtected = 0;

        void* tTree = il2cpp_type_get_object(il2cpp_class_get_type(cTree));
        if (tTree) {
            void* tArr = fn_FindAll(tTree, mi_FindAll);
            if (tArr) {
                unsigned tn = il2cpp_array_length(tArr);
                void** tItems = (void**)((char*)tArr + 0x20);
                for (unsigned i = 0; i < tn; i++) {
                    void* tree = tItems[i];
                    if (!tree || !IsActiveComponent(tree)) continue;
                    if (offChopped && *(bool*)((char*)tree + offChopped)) continue;
                    if (offAnimator) {
                        void* anim = *(void**)((char*)tree + offAnimator);
                        if (!anim || !IsUnityObjectAlive(anim)) continue;
                    }

                    float tx = GetObjectX(tree);
                    bool nearProtected = false;
                    for (float px : protectedX) {
                        if (std::abs(tx - px) < 9.0f) {
                            nearProtected = true;
                            skippedProtected++;
                            break;
                        }
                    }
                    if (nearProtected) continue;

                    if (hasLeft && tx < leftWallX && tx >= leftWallX - 30.0f) {
                        leftTrees.push_back({ tree, tx });
                    } else if (hasRight && tx > rightWallX && tx <= rightWallX + 30.0f) {
                        rightTrees.push_back({ tree, tx });
                    }
                }
            }
        }

        // Order closest to each outer wall first (outward clearing matches KTC forest frontier direction)
        std::sort(leftTrees.begin(), leftTrees.end(), [](const TreeCandidate& a, const TreeCandidate& b) {
            return a.x > b.x;
        });
        std::sort(rightTrees.begin(), rightTrees.end(), [](const TreeCandidate& a, const TreeCandidate& b) {
            return a.x < b.x;
        });

        int cleared = 0;
        auto FellBatch = [&](const std::vector<TreeCandidate>& batch, bool fellRight, int limit) {
            int countSide = 0;
            for (const auto& tc : batch) {
                if (countSide >= limit) break;
                if (!IsActiveComponent(tc.ptr)) continue;
                if (offChopped && *(bool*)((char*)tc.ptr + offChopped)) continue;

                void* args[1] = { &fellRight };
                void* exc = nullptr;
                il2cpp_runtime_invoke(miCollapse, tc.ptr, args, &exc);
                if (!exc) {
                    if (offChopped) *(bool*)((char*)tc.ptr + offChopped) = true;
                    cleared++;
                    countSide++;
                }
            }
        };

        FellBatch(leftTrees, false, 20);
        FellBatch(rightTrees, true, 20);

        LogVerbose("FOREST", "ClearForestNearWalls: protectVagrant=%s protectMerchant=%s markers=%zu skipped=%d left=%zu right=%zu felled=%d",
                   g_config.protectCampsWhenClearing ? "ON" : "OFF",
                   g_config.protectMerchantCamp ? "ON" : "OFF",
                   protectedX.size(), skippedProtected, leftTrees.size(), rightTrees.size(), cleared);

        LogType clearType = (cleared > 0) ? LogType::Success : LogType::Info;
        if (hasLeft && hasRight) {
            LogAction("ClearForest", clearType, TR_RAW("TOAST_FOREST_BOTH_FMT"), cleared);
        } else if (hasLeft) {
            LogAction("ClearForest", clearType, TR_RAW("TOAST_FOREST_LEFT_FMT"), cleared);
        } else if (hasRight) {
            LogAction("ClearForest", clearType, TR_RAW("TOAST_FOREST_RIGHT_FMT"), cleared);
        }
    });
}

void SetAutoChopTrees(bool enable) {
    EnsureAttached();
    void* cTree = FindClass("Assembly-CSharp", "", "WorkableTree");
    if (!cTree) return;
    void* fAuto = FindField(cTree, "AutoChopTrees");
    if (fAuto && il2cpp_field_static_set_value) {
        bool val = enable;
        il2cpp_field_static_set_value(fAuto, &val);
    }
}

void CutSelectedTrees() {
    static DWORD s_lastCutSelectedTick = 0;
    DWORD nowClick = GetTickCount();
    if (nowClick - s_lastCutSelectedTick < 500) return;
    s_lastCutSelectedTick = nowClick;

    QueueAction([]() {
        EnsureAttached();
        if (!fn_FindAll) return;

        void* cTree = FindClass("Assembly-CSharp", "", "WorkableTree");
        if (!cTree) return;
        size_t offChopped  = FieldOffset(cTree, "_chopped");
        size_t offMarked   = FieldOffset(cTree, "_marked");
        size_t offStrength = FieldOffset(cTree, "strength");
        void* miOnJobFinish = FindMethod(cTree, "OnJobFinish", 1);
        void* miCollapse    = FindMethod(cTree, "CollapseTree", 1);

        void* cPayTree = FindClass("Assembly-CSharp", "", "PayableTree");
        void* tPayTree = cPayTree ? il2cpp_type_get_object(il2cpp_class_get_type(cPayTree)) : nullptr;
        size_t offSelP1 = cPayTree ? FieldOffset(cPayTree, "<selectedByP1>k__BackingField") : 0;
        size_t offSelP2 = cPayTree ? FieldOffset(cPayTree, "<selectedByP2>k__BackingField") : 0;
        void* miGetSelP1 = cPayTree ? FindMethod(cPayTree, "get_selectedByP1", 0) : nullptr;
        void* miGetSelP2 = cPayTree ? FindMethod(cPayTree, "get_selectedByP2", 0) : nullptr;

        void* tTree = il2cpp_type_get_object(il2cpp_class_get_type(cTree));
        void* arr = tTree ? fn_FindAll(tTree, mi_FindAll) : nullptr;
        if (!arr) {
            LogAction("CutTrees", LogType::Info, "%s", TR_RAW("TOAST_CUT_SELECTED_NONE"));
            return;
        }

        unsigned tn = il2cpp_array_length(arr);
        void** tItems = (void**)((char*)arr + 0x20);
        int cutCount = 0;
        bool bRight = true;

        // First pass: collect explicitly marked trees; only fall back to hovered tree if zero trees are marked
        std::vector<void*> markedTrees;
        std::vector<void*> hoveredTrees;
        for (unsigned i = 0; i < tn; i++) {
            void* tree = tItems[i];
            if (!tree || !IsActiveComponent(tree)) continue;
            if (offChopped && *(bool*)((char*)tree + offChopped)) continue;

            if (offMarked && *(bool*)((char*)tree + offMarked)) {
                markedTrees.push_back(tree);
                continue;
            }
            if (markedTrees.empty() && tPayTree && fn_get_gameObject && fn_GetComponent) {
                void* go = fn_get_gameObject(tree, mi_get_gameObject);
                void* pt = go ? fn_GetComponent(go, tPayTree, mi_GetComponent) : nullptr;
                if (pt && IsUnityObjectAlive(pt)) {
                    bool isHovered = false;
                    if (offSelP1 && *(bool*)((char*)pt + offSelP1)) isHovered = true;
                    if (!isHovered && offSelP2 && *(bool*)((char*)pt + offSelP2)) isHovered = true;
                    if (!isHovered && miGetSelP1) {
                        void* exc = nullptr;
                        void* res = il2cpp_runtime_invoke(miGetSelP1, pt, nullptr, &exc);
                        if (!exc && res && *(bool*)il2cpp_object_unbox(res)) isHovered = true;
                    }
                    if (!isHovered && miGetSelP2) {
                        void* exc = nullptr;
                        void* res = il2cpp_runtime_invoke(miGetSelP2, pt, nullptr, &exc);
                        if (!exc && res && *(bool*)il2cpp_object_unbox(res)) isHovered = true;
                    }
                    if (isHovered) hoveredTrees.push_back(tree);
                }
            }
        }

        const auto& targets = !markedTrees.empty() ? markedTrees : hoveredTrees;
        for (void* tree : targets) {

            if (offStrength) *(int*)((char*)tree + offStrength) = 1;
            bool ok = false;
            if (miOnJobFinish) {
                void* args[1] = { nullptr };
                void* exc = nullptr;
                il2cpp_runtime_invoke(miOnJobFinish, tree, args, &exc);
                if (!exc) ok = true;
            }
            if (!ok && miCollapse) {
                void* args[1] = { &bRight };
                void* exc = nullptr;
                il2cpp_runtime_invoke(miCollapse, tree, args, &exc);
                if (!exc) {
                    if (offChopped) *(bool*)((char*)tree + offChopped) = true;
                    ok = true;
                }
            }
            if (ok) cutCount++;
        }

        if (cutCount > 0) {
            LogAction("CutTrees", LogType::Success, TR_RAW("TOAST_CUT_SELECTED_FMT"), cutCount);
        } else {
            LogAction("CutTrees", LogType::Info, "%s", TR_RAW("TOAST_CUT_SELECTED_NONE"));
        }
    });
}

void UnmarkMarkedTrees() {
    static DWORD s_lastUnmarkTick = 0;
    DWORD nowClick = GetTickCount();
    if (nowClick - s_lastUnmarkTick < 400) return;
    s_lastUnmarkTick = nowClick;

    QueueAction([]() {
        EnsureAttached();
        if (!fn_FindAll) return;

        void* cTree = FindClass("Assembly-CSharp", "", "WorkableTree");
        if (!cTree) return;
        size_t offChopped = FieldOffset(cTree, "_chopped");
        size_t offMarked  = FieldOffset(cTree, "_marked");
        size_t offMarks   = FieldOffset(cTree, "chopMarks");
        if (!offMarked) return;

        void* cPayTree = FindClass("Assembly-CSharp", "", "PayableTree");
        void* tPayTree = cPayTree ? il2cpp_type_get_object(il2cpp_class_get_type(cPayTree)) : nullptr;
        void* cBehaviour = FindClass("UnityEngine.CoreModule", "UnityEngine", "Behaviour");
        void* miSetEnabled = cBehaviour ? FindMethod(cBehaviour, "set_enabled", 1) : nullptr;
        void* cRenderer = FindClass("UnityEngine.CoreModule", "UnityEngine", "Renderer");
        void* miRendSetEnabled = cRenderer ? FindMethod(cRenderer, "set_enabled", 1) : nullptr;

        void* tTree = il2cpp_type_get_object(il2cpp_class_get_type(cTree));
        void* arr = tTree ? fn_FindAll(tTree, mi_FindAll) : nullptr;
        if (!arr) {
            LogAction("UnmarkTrees", LogType::Info, "%s", TR_RAW("TOAST_UNMARK_TREES_NONE"));
            return;
        }

        unsigned tn = il2cpp_array_length(arr);
        void** tItems = (void**)((char*)arr + 0x20);
        int unmarked = 0;

        for (unsigned i = 0; i < tn; i++) {
            void* tree = tItems[i];
            if (!tree || !IsActiveComponent(tree)) continue;
            if (offChopped && *(bool*)((char*)tree + offChopped)) continue;
            if (!*(bool*)((char*)tree + offMarked)) continue;

            // Clear chop mark flag
            *(bool*)((char*)tree + offMarked) = false;
            unmarked++;

            // Hide visual chop mark sprites if present
            if (offMarks && miRendSetEnabled) {
                void* marksArr = *(void**)((char*)tree + offMarks);
                if (marksArr) {
                    unsigned mn = il2cpp_array_length(marksArr);
                    void** mItems = (void**)((char*)marksArr + 0x20);
                    bool bFalse = false;
                    void* args[1] = { &bFalse };
                    for (unsigned m = 0; m < mn && m < 16; m++) {
                        if (mItems[m] && IsUnityObjectAlive(mItems[m])) {
                            il2cpp_runtime_invoke(miRendSetEnabled, mItems[m], args, nullptr);
                        }
                    }
                }
            }

            // Re-enable PayableTree component if it was disabled on mark
            if (tPayTree && miSetEnabled && fn_get_gameObject && fn_GetComponent) {
                void* go = fn_get_gameObject(tree, mi_get_gameObject);
                void* pt = go ? fn_GetComponent(go, tPayTree, mi_GetComponent) : nullptr;
                if (pt && IsUnityObjectAlive(pt)) {
                    bool bTrue = true;
                    void* args[1] = { &bTrue };
                    il2cpp_runtime_invoke(miSetEnabled, pt, args, nullptr);
                }
            }
        }

        if (unmarked > 0) {
            DoAddCoinsDirect(unmarked);
            LogAction("UnmarkTrees", LogType::Success, TR_RAW("TOAST_UNMARK_TREES_FMT"), unmarked, unmarked);
        } else {
            LogAction("UnmarkTrees", LogType::Info, "%s", TR_RAW("TOAST_UNMARK_TREES_NONE"));
        }
    });
}

void CancelNearestConstruction() {
    static DWORD s_lastCancelBuildTick = 0;
    DWORD nowClick = GetTickCount();
    if (nowClick - s_lastCancelBuildTick < 500) return;
    s_lastCancelBuildTick = nowClick;

    QueueAction([]() {
        EnsureAttached();
        void* player = GetCurrentPlayer();
        if (!player || !fn_FindAll || !fn_get_transform || !fn_get_position || !fn_get_gameObject) return;

        void* pTr = fn_get_transform(player, mi_get_transform);
        if (!pTr) return;
        float px = fn_get_position(pTr, mi_get_position).x;

        void* cScaff = FindClass("Assembly-CSharp", "", "Scaffolding");
        void* cWB = FindClass("Assembly-CSharp", "", "WorkableBuilding");
        void* cCBC = FindClass("Assembly-CSharp", "", "ConstructionBuildingComponent");
        void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
        void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
        void* cPrefabs = FindClass("Assembly-CSharp", "", "PrefabManager");
        if ((!cScaff && !cWB) || !cObj || !cMgr || !cPrefabs) {
            LogAction("CancelBuild", LogType::Error, "CancelBuild init failed (cScaff=%p cWB=%p cPrefabs=%p)", cScaff, cWB, cPrefabs);
            return;
        }

        void* miScaffGetBuild = cScaff ? FindMethod(cScaff, "get_Building", 0) : nullptr;
        void* miUnderConst = cWB ? FindMethod(cWB, "get_UnderConstruction", 0) : nullptr;
        size_t offCBC = cWB ? FieldOffset(cWB, "_constructionBuilding") : 0;
        size_t offScaff = cCBC ? FieldOffset(cCBC, "_scaffolding") : 0;
        void* miDestroy = FindMethod(cObj, "Destroy", 1);
        void* miMgrInst = FindMethod(cMgr, "get_Inst", 0);
        size_t offPrefabs = FieldOffset(cMgr, "prefabs");
        void* miGetPrefabById = FindMethod(cPrefabs, "GetPrefabById", 1);
        if (!miDestroy || !miMgrInst || !offPrefabs || !miGetPrefabById || !fn_SpawnGO) return;

        void* bestScaffGo = nullptr;
        void* bestBuildGo = nullptr;
        float bestDist = 18.0f;
        float bestX = 0.0f;

        // 1. Primary search: active Scaffolding objects (always active while construction is in progress!)
        if (cScaff) {
            void* tScaff = il2cpp_type_get_object(il2cpp_class_get_type(cScaff));
            void* sArr = tScaff ? fn_FindAll(tScaff, mi_FindAll) : nullptr;
            if (sArr) {
                unsigned sn = il2cpp_array_length(sArr);
                void** sItems = (void**)((char*)sArr + 0x20);
                for (unsigned i = 0; i < sn; i++) {
                    void* sc = sItems[i];
                    if (!sc || !IsActiveComponent(sc)) continue;
                    void* tr = fn_get_transform(sc, mi_get_transform);
                    if (!tr) continue;
                    float wx = fn_get_position(tr, mi_get_position).x;
                    float d = std::abs(wx - px);
                    if (d < bestDist) {
                        bestDist = d;
                        bestX = wx;
                        bestScaffGo = fn_get_gameObject(sc, mi_get_gameObject);
                        bestBuildGo = nullptr;
                        if (miScaffGetBuild) {
                            void* exc = nullptr;
                            void* bGo = il2cpp_runtime_invoke(miScaffGetBuild, sc, nullptr, &exc);
                            if (!exc && bGo && IsUnityObjectAlive(bGo)) bestBuildGo = bGo;
                        }
                    }
                }
            }
        }

        // 2. Fallback search: WorkableBuilding where UnderConstruction == true
        if (!bestScaffGo && cWB && miUnderConst) {
            void* tWB = il2cpp_type_get_object(il2cpp_class_get_type(cWB));
            void* arr = tWB ? fn_FindAll(tWB, mi_FindAll) : nullptr;
            if (arr) {
                unsigned n = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < n; i++) {
                    void* wb = items[i];
                    if (!wb || !IsActiveComponent(wb)) continue;
                    void* exc = nullptr;
                    void* res = il2cpp_runtime_invoke(miUnderConst, wb, nullptr, &exc);
                    if (exc || !res || !*(bool*)il2cpp_object_unbox(res)) continue;
                    void* tr = fn_get_transform(wb, mi_get_transform);
                    if (!tr) continue;
                    float wx = fn_get_position(tr, mi_get_position).x;
                    float d = std::abs(wx - px);
                    if (d < bestDist) {
                        bestDist = d;
                        bestX = wx;
                        bestBuildGo = fn_get_gameObject(wb, mi_get_gameObject);
                        bestScaffGo = nullptr;
                        if (offCBC && offScaff) {
                            void* cbc = *(void**)((char*)wb + offCBC);
                            if (cbc && IsUnityObjectAlive(cbc)) {
                                void* sc = *(void**)((char*)cbc + offScaff);
                                if (sc && IsUnityObjectAlive(sc)) bestScaffGo = fn_get_gameObject(sc, mi_get_gameObject);
                            }
                        }
                    }
                }
            }
        }

        if (!bestScaffGo && !bestBuildGo) {
            LogAction("CancelBuild", LogType::Info, "%s", TR_RAW("TOAST_CANCEL_BUILD_NONE"));
            return;
        }

        // Find recorded pre-upgrade prefab matching this construction site
        int matchIdx = -1;
        float matchDist = 4.5f;
        for (int i = (int)s_pendingBuildingUndos.size() - 1; i >= 0; i--) {
            float d = std::abs(s_pendingBuildingUndos[i].pos.x - bestX);
            if (d < matchDist) {
                matchDist = d;
                matchIdx = i;
            }
        }

        if (matchIdx < 0) {
            LogAction("CancelBuild", LogType::Info, "Found construction at X=%.1f, but it was started before this session (undos=%zu)", bestX, s_pendingBuildingUndos.size());
            return;
        }

        PendingBuildingUndo entry = s_pendingBuildingUndos[matchIdx];

        // Resolve original pre-upgrade prefab BEFORE destroying anything so we never leave a broken slot
        void* mgr = il2cpp_runtime_invoke(miMgrInst, nullptr, nullptr, nullptr);
        void* prefabs = mgr ? *(void**)((char*)mgr + offPrefabs) : nullptr;
        if (!prefabs) return;

        int pidArg = entry.prefabId;
        void* pArgs[1] = { &pidArg };
        void* exc = nullptr;
        void* origPrefab = il2cpp_runtime_invoke(miGetPrefabById, prefabs, pArgs, &exc);
        if (exc || !IsUnityObjectAlive(origPrefab)) {
            LogAction("CancelBuild", LogType::Error, "Failed to resolve original prefab ID %d", entry.prefabId);
            return;
        }

        // 1. Spawn original pre-upgrade building back at exact position & parent
        Quaternion rot = { 0.0f, 0.0f, 0.0f, 1.0f };
        void* safeParent = (entry.parent && IsUnityObjectAlive(entry.parent)) ? entry.parent : nullptr;
        void* restored = fn_SpawnGO(origPrefab, entry.pos, rot, safeParent, true, true, false, mi_SpawnGO);
        if (!IsUnityObjectAlive(restored)) {
            restored = fn_SpawnGO(origPrefab, entry.pos, rot, safeParent, false, false, true, mi_SpawnGO);
        }
        if (!IsUnityObjectAlive(restored)) {
            LogAction("CancelBuild", LogType::Error, "Failed to respawn original prefab ID %d", entry.prefabId);
            return;
        }

        // 2. Destroy Scaffolding and the in-progress Building GameObject
        if (bestScaffGo && IsUnityObjectAlive(bestScaffGo)) {
            void* dArgs[1] = { bestScaffGo };
            il2cpp_runtime_invoke(miDestroy, nullptr, dArgs, nullptr);
        }
        if (bestBuildGo && bestBuildGo != bestScaffGo && IsUnityObjectAlive(bestBuildGo)) {
            void* dArgs[1] = { bestBuildGo };
            il2cpp_runtime_invoke(miDestroy, nullptr, dArgs, nullptr);
        }

        // 3. Refund exact paid coins and erase undo record
        s_pendingBuildingUndos.erase(s_pendingBuildingUndos.begin() + matchIdx);
        if (entry.paidCoins > 0) {
            DoAddCoinsDirect(entry.paidCoins);
        }
        LogAction("CancelBuild", LogType::Success, TR_RAW("TOAST_CANCEL_BUILD_FMT"), entry.paidCoins);
    });
}

void RemoteBuyShopUnit(int shopKind) {
    QueueAction([shopKind]() {
        EnsureAttached();
        EnsureWalletMethods();
        void* player = GetCurrentPlayer();
        if (!player || !IsUnityObjectAlive(player) || !fn_FindAll || !mi_FindAll) return;

        static const char* kShopNames[7] = { "Archer", "Worker", "Farmer", "Pike", "Explosive Barrel", "Knight Banner", "Iron Sword" };
        const char* unitLabel = (shopKind >= 0 && shopKind < 7) ? kShopNames[shopKind] : "Unit";

        static void* s_typePayableShop = nullptr;
        static void* s_typeWorkshopBarrel = nullptr;
        static void* s_typePayableShield = nullptr;
        static void* s_typePayableForge = nullptr;
        static void* s_typeShopTag = nullptr;
        static size_t s_offShopTagType = 0;
        static size_t s_offForgeSide = 0;
        static size_t s_offInteractingPlayer = 0;
        static void* s_miShopCanPay = nullptr;
        static void* s_miShopPay = nullptr;
        static void* s_miBarrelCanPay = nullptr;
        static void* s_miBarrelPay = nullptr;
        static void* s_miShieldCanPay = nullptr;
        static void* s_miShieldPay = nullptr;
        static void* s_miForgeCanPay = nullptr;
        static void* s_miForgePay = nullptr;
        static void* s_miGetPrice = nullptr;
        static bool s_rsInited = false;
        if (!s_rsInited) {
            void* cShop = FindClass("Assembly-CSharp", "", "PayableShop");
            if (cShop) {
                s_typePayableShop = il2cpp_type_get_object(il2cpp_class_get_type(cShop));
                s_miShopCanPay    = FindMethod(cShop, "CanPay", 1);
                s_miShopPay       = FindMethod(cShop, "Pay", 0);
            }
            void* cBarrel = FindClass("Assembly-CSharp", "", "PayableWorkshopBarrel");
            if (cBarrel) {
                s_typeWorkshopBarrel = il2cpp_type_get_object(il2cpp_class_get_type(cBarrel));
                s_miBarrelCanPay     = FindMethod(cBarrel, "CanPay", 1);
                s_miBarrelPay        = FindMethod(cBarrel, "Pay", 0);
            }
            void* cShield = FindClass("Assembly-CSharp", "", "PayableShield");
            if (cShield) {
                s_typePayableShield = il2cpp_type_get_object(il2cpp_class_get_type(cShield));
                s_miShieldCanPay    = FindMethod(cShield, "CanPay", 1);
                s_miShieldPay       = FindMethod(cShield, "Pay", 0);
            }
            void* cForge = FindClass("Assembly-CSharp", "", "PayableForge");
            if (cForge) {
                s_typePayableForge = il2cpp_type_get_object(il2cpp_class_get_type(cForge));
                s_miForgeCanPay    = FindMethod(cForge, "CanPay", 1);
                s_miForgePay       = FindMethod(cForge, "Pay", 0);
                s_offForgeSide     = FieldOffset(cForge, "side");
            }
            void* cTag = FindClass("Assembly-CSharp", "", "ShopTag");
            if (cTag) {
                s_typeShopTag = il2cpp_type_get_object(il2cpp_class_get_type(cTag));
                s_offShopTagType = FieldOffset(cTag, "type");
            }
            void* cPayable = FindClass("Assembly-CSharp", "", "Payable");
            if (cPayable) {
                s_miGetPrice = FindMethod(cPayable, "GetPlayerPrice", 1);
                s_offInteractingPlayer = FieldOffset(cPayable, "_interactingPlayer");
                if (!s_miShopCanPay)   s_miShopCanPay   = FindMethod(cPayable, "CanPay", 1);
                if (!s_miBarrelCanPay) s_miBarrelCanPay = FindMethod(cPayable, "CanPay", 1);
                if (!s_miShieldCanPay) s_miShieldCanPay = FindMethod(cPayable, "CanPay", 1);
                if (!s_miForgeCanPay)  s_miForgeCanPay  = FindMethod(cPayable, "CanPay", 1);
            }
            s_rsInited = true;
        }
        void* miCanPay = (shopKind == 4) ? s_miBarrelCanPay :
                         (shopKind == 5) ? s_miShieldCanPay : s_miShopCanPay;
        void* miPay    = (shopKind == 4) ? s_miBarrelPay :
                         (shopKind == 5) ? s_miShieldPay : s_miShopPay;
        if (!miCanPay || !s_miGetPrice || !miPay) {
            LogAction("RemoteShop", LogType::Error, "Remote Shop API unavailable");
            return;
        }

        float playerX = 0.0f;
        if (fn_get_transform && fn_get_position) {
            void* pTr = fn_get_transform(player, mi_get_transform);
            if (IsUnityObjectAlive(pTr)) playerX = fn_get_position(pTr, mi_get_position).x;
        }

        auto checkCanPay = [&](void* payable) -> bool {
            void* args[1] = { player };
            void* exc = nullptr;
            void* res = il2cpp_runtime_invoke(miCanPay, payable, args, &exc);
            if (exc || !res) return false;
            return (*(bool*)((char*)res + 0x10));
        };

        auto getPayableX = [&](void* payable) -> float {
            if (!fn_get_transform || !fn_get_position) return 0.0f;
            void* tr = fn_get_transform(payable, mi_get_transform);
            if (!IsUnityObjectAlive(tr)) return 0.0f;
            return fn_get_position(tr, mi_get_position).x;
        };

        void* bestShop = nullptr;
        float bestDist = 1e9f;
        bool anyMatchingBuilt = false;

        if (shopKind == 4) {
            // Explosive Barrel (PayableWorkshopBarrel)
            if (s_typeWorkshopBarrel) {
                void* arr = fn_FindAll(s_typeWorkshopBarrel, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* b = items[i];
                        if (!b || !IsUnityObjectAlive(b)) continue;
                        void* go = fn_get_gameObject ? fn_get_gameObject(b, mi_get_gameObject) : nullptr;
                        if (!go || !IsUnityObjectAlive(go) || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) continue;
                        anyMatchingBuilt = true;
                        if (!checkCanPay(b)) continue;
                        float d = std::abs(getPayableX(b) - playerX);
                        if (d < bestDist) { bestDist = d; bestShop = b; }
                    }
                }
            }
        } else if (shopKind == 5) {
            // Knight Banner / Keep Shield (PayableShield on Stone/Iron Castle)
            if (s_typePayableShield) {
                void* arr = fn_FindAll(s_typePayableShield, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* sh = items[i];
                        if (!sh || !IsUnityObjectAlive(sh)) continue;
                        void* go = fn_get_gameObject ? fn_get_gameObject(sh, mi_get_gameObject) : nullptr;
                        if (!go || !IsUnityObjectAlive(go) || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) continue;
                        anyMatchingBuilt = true;
                        if (!checkCanPay(sh)) continue;
                        float d = std::abs(getPayableX(sh) - playerX);
                        if (d < bestDist) { bestDist = d; bestShop = sh; }
                    }
                }
            }
        } else if (s_typePayableShop && s_typeShopTag && s_offShopTagType && fn_get_gameObject && fn_GetComponent) {
            void* arr = fn_FindAll(s_typePayableShop, mi_FindAll);
            if (arr) {
                unsigned n = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < n; ++i) {
                    void* sh = items[i];
                    if (!sh || !IsUnityObjectAlive(sh)) continue;
                    void* go = fn_get_gameObject(sh, mi_get_gameObject);
                    if (!go || !IsUnityObjectAlive(go) || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) continue;
                    void* tag = fn_GetComponent(go, s_typeShopTag, mi_GetComponent);
                    if (!tag || !IsUnityObjectAlive(tag)) continue;
                    int st = *(int*)((char*)tag + s_offShopTagType);
                    bool match = false;
                    if (shopKind == 0) match = (st == 0); // Bow
                    else if (shopKind == 1) match = (st == 1); // Hammer
                    else if (shopKind == 2) match = (st == 2); // Scythe
                    else if (shopKind == 3) match = (st == 9 || st == 10 || st == 7 || st == 8 || st == 16); // PikeLeft/Right, NinjaLeft/Right, JavelinShop
                    else if (shopKind == 6) match = (st == 5); // Forge (Iron Sword shop!)
                    if (!match) continue;
                    anyMatchingBuilt = true;
                    if (!checkCanPay(sh)) continue;
                    float d = std::abs(getPayableX(sh) - playerX);
                    if (d < bestDist) { bestDist = d; bestShop = sh; }
                }
            }
            // Fallback for Iron Sword / Knight Armor on PayableForge (Side.Left == -1) if no PayableShop(Forge) matched
            if (shopKind == 6 && !bestShop && s_typePayableForge && s_miForgeCanPay && s_miForgePay) {
                void* arrF = fn_FindAll(s_typePayableForge, mi_FindAll);
                if (arrF) {
                    miCanPay = s_miForgeCanPay;
                    miPay    = s_miForgePay;
                    unsigned n = il2cpp_array_length(arrF);
                    void** items = (void**)((char*)arrF + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* f = items[i];
                        if (!f || !IsUnityObjectAlive(f)) continue;
                        void* go = fn_get_gameObject ? fn_get_gameObject(f, mi_get_gameObject) : nullptr;
                        if (!go || !IsUnityObjectAlive(go) || (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier))) continue;
                        if (s_offForgeSide && *(int*)((char*)f + s_offForgeSide) != -1 /*Side.Left*/) continue;
                        anyMatchingBuilt = true;
                        if (!checkCanPay(f)) continue;
                        float d = std::abs(getPayableX(f) - playerX);
                        if (d < bestDist) { bestDist = d; bestShop = f; }
                    }
                }
            }
        }

        if (!anyMatchingBuilt) {
            LogAction("RemoteShop", LogType::Error, "No %s shop built on this island", unitLabel);
            return;
        }
        if (!bestShop) {
            LogAction("RemoteShop", LogType::Info, "%s shop is full or unavailable", unitLabel);
            return;
        }

        // Compute actual price (respects One Coin Everything automatically via GetPlayerPrice hook)
        int price = 0;
        {
            void* args[1] = { player };
            void* exc = nullptr;
            void* res = il2cpp_runtime_invoke(s_miGetPrice, bestShop, args, &exc);
            if (!exc && res) price = *(int*)((char*)res + 0x10);
        }
        if (price < 0) price = 0;

        void* wallet = GetPlayerWallet();
        int curCoins = wallet ? ReadWalletCoins(wallet) : 0;
        if (price > 0 && curCoins < price) {
            LogAction("RemoteShop", LogType::Error, "Not enough coins for %s (need %d, have %d)", unitLabel, price, curCoins);
            return;
        }

        if (price > 0 && wallet) {
            RemoveWalletCoins(wallet, price);
        }

        // Set _interactingPlayer temporarily so PayableShop.Pay() (e.g. ShopScythe/ShopForge stats) never sees null
        void* prevInteracting = nullptr;
        if (s_offInteractingPlayer) {
            prevInteracting = *(void**)((char*)bestShop + s_offInteractingPlayer);
            *(void**)((char*)bestShop + s_offInteractingPlayer) = player;
        }

        void* excPay = nullptr;
        il2cpp_runtime_invoke(miPay, bestShop, nullptr, &excPay);

        if (s_offInteractingPlayer) {
            *(void**)((char*)bestShop + s_offInteractingPlayer) = prevInteracting;
        }

        if (excPay) {
            // Refund if Pay() threw
            if (price > 0 && wallet) DoAddCoinsDirect(price);
            LogAction("RemoteShop", LogType::Error, "Failed to purchase %s", unitLabel);
            return;
        }

        LogAction("RemoteShop", LogType::Success, "Bought %s (-%d coins)", unitLabel, price);
    });
}

void SummonMountNearX(float worldX) {
    QueueAction([worldX]() {
        EnsureAttached();
        void* player = GetCurrentPlayer();
        if (!player || !fn_FindAll || !fn_get_transform || !fn_get_position || !fn_set_position) return;

        static void* s_typeSteed = nullptr;
        if (!s_typeSteed) {
            void* cS = FindClass("Assembly-CSharp", "", "Steed");
            if (cS) s_typeSteed = il2cpp_type_get_object(il2cpp_class_get_type(cS));
        }
        if (!s_typeSteed) return;

        void* playerTr = fn_get_transform(player, mi_get_transform);
        if (!playerTr) return;
        Vector3 playerPos = fn_get_position(playerTr, mi_get_position);

        // Identify currently ridden steed so we don't teleport the mount under the monarch
        void* riddenSteed = nullptr;
        if (off_playerSteed) riddenSteed = *(void**)((char*)player + off_playerSteed);

        void* arr = fn_FindAll(s_typeSteed, mi_FindAll);
        if (!arr) return;
        size_t len = *(size_t*)((char*)arr + 0x18);
        void** items = (void**)((char*)arr + 0x20);

        void* bestSteed = nullptr;
        float bestDist = 22.0f; // Only match a steed actually near the clicked minimap POI
        for (size_t i = 0; i < len; i++) {
            void* st = items[i];
            if (!IsUnityObjectAlive(st) || st == riddenSteed) continue;
            void* tr = fn_get_transform(st, mi_get_transform);
            if (!tr) continue;
            Vector3 p = fn_get_position(tr, mi_get_position);
            float d = std::abs(p.x - worldX);
            if (d < bestDist) {
                bestDist = d;
                bestSteed = st;
            }
        }

        if (!bestSteed) {
            LogAction("Minimap", LogType::Error, "%s", TR_RAW("TOAST_SUMMON_MOUNT_LOCKED"));
            return;
        }

        // Guard against summoning a mount that is still locked behind gems/coins at its spawn
        if (fn_get_gameObject && fn_GetComponent) {
            static void* s_typePayable = nullptr;
            static size_t s_offPayCurrency = 0;
            static size_t s_offPayPrice = 0;
            static bool s_payMountInited = false;
            if (!s_payMountInited) {
                void* cPay = FindClass("Assembly-CSharp", "", "Payable");
                if (cPay) {
                    s_typePayable = il2cpp_type_get_object(il2cpp_class_get_type(cPay));
                    s_offPayCurrency = FieldOffset(cPay, "currencyType");
                    s_offPayPrice = FieldOffset(cPay, "price");
                }
                s_payMountInited = true;
            }
            void* go = fn_get_gameObject(bestSteed, mi_get_gameObject);
            void* pay = (go && s_typePayable) ? fn_GetComponent(go, s_typePayable, mi_GetComponent) : nullptr;
            if (pay && IsUnityObjectAlive(pay) && s_offPayCurrency && s_offPayPrice) {
                int cType = *(int*)((char*)pay + s_offPayCurrency); // 1 = Gems
                int price = *(int*)((char*)pay + s_offPayPrice);
                if (cType == 1 && price > 0) {
                    LogAction("Minimap", LogType::Error, "%s", TR_RAW("TOAST_SUMMON_MOUNT_LOCKED"));
                    return;
                }
            }
        }

        void* stTr = fn_get_transform(bestSteed, mi_get_transform);
        if (!stTr) return;
        Vector3 stPos = fn_get_position(stTr, mi_get_position);
        Vector3 dst = { playerPos.x + 2.0f, stPos.y, stPos.z };
        fn_set_position(stTr, dst, mi_set_position);
        LogAction("Minimap", LogType::Success, "Summoned mount to monarch (from X=%.1f)", stPos.x);
    });
}

void LaunchSquadAssaultAtX(float worldX, float castleX) {
    QueueAction([worldX, castleX]() {
        EnsureAttached();
        int toSide = (worldX < castleX) ? -1 : 1;
        int fromSide = -toSide;
        TransferKnightSquad(fromSide, toSide);
        LogAction("Minimap", LogType::Success, "Rallied knight squad toward %s portal (X=%.1f)",
                  toSide < 0 ? "West" : "East", worldX);
    });
}

void ResetKnightSquadRally() {
    QueueAction([]() {
        EnsureAttached();
        g_activeKnightSide = 0; // Restore vanilla side assignment for new knights

        void* k = GetKingdomSingleton();
        if (!k) {
            LogAction("SquadRally", LogType::Success, "Squad rally reset to balanced");
            return;
        }

        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        void* cKnight = FindClass("Assembly-CSharp", "", "Knight");
        void* cArcher = FindClass("Assembly-CSharp", "", "Archer");
        void* cStateMachine = FindClass("Assembly-CSharp", "", "StateMachine");
        if (!cKingdom || !cKnight) return;

        size_t offKnights = FieldOffset(cKingdom, "_knights");
        if (!offKnights) offKnights = FieldOffset(cKingdom, "knights");
        void* miSetSide = FindMethod(cKnight, "set_side", 1);
        if (!offKnights || !miSetSide) return;

        size_t offArchers = FieldOffset(cKnight, "_archers");
        size_t offRetWall = FieldOffset(cKnight, "returnToWallTime");
        size_t offFsm = FieldOffset(cKnight, "_fsm");

        void* fGoToWall = FindField(cKnight, "GoToWall");
        int stateGoToWall = 1;
        if (fGoToWall && il2cpp_field_static_get_value) {
            il2cpp_field_static_get_value(fGoToWall, &stateGoToWall);
        }

        void* miSetGuardSide = cArcher ? FindMethod(cArcher, "SetGuardSide", 2) : nullptr;
        void* miGoToState = cStateMachine ? FindMethod(cStateMachine, "GoToState", 1) : nullptr;
        void* miRankKnights = FindMethod(cKingdom, "RankKnights", 0);

        void* hs = *(void**)((char*)k + offKnights);
        if (!hs) return;
        void* hsKlass = *(void**)hs;
        size_t offSlots = FieldOffset(hsKlass, "m_slots");
        if (!offSlots) offSlots = FieldOffset(hsKlass, "_slots");
        size_t offLast = FieldOffset(hsKlass, "m_lastIndex");
        if (!offLast) offLast = FieldOffset(hsKlass, "_lastIndex");

        int leftCount = 0, rightCount = 0;
        if (offSlots && offLast) {
            void* slotsArr = *(void**)((char*)hs + offSlots);
            int lastIdx = *(int*)((char*)hs + offLast);
            if (slotsArr && lastIdx > 0) {
                char* baseSlots = (char*)slotsArr + 0x20;
                int idx = 0;
                for (int s = 0; s < lastIdx; ++s) {
                    char* slot = baseSlots + s * 16;
                    if (*(int*)(slot + 0) < 0) continue;
                    void* knight = *(void**)(slot + 8);
                    if (!knight || !IsUnityObjectAlive(knight)) continue;

                    int target = (idx % 2 == 0) ? -1 : 1;
                    idx++;
                    void* args[1] = { &target };
                    void* exc = nullptr;
                    il2cpp_runtime_invoke(miSetSide, knight, args, &exc);
                    if (!exc) {
                        if (target < 0) leftCount++; else rightCount++;
                        if (offRetWall)  *(float*)((char*)knight + offRetWall) = 0.0f;

                        if (offArchers && miSetGuardSide) {
                            void* archerHs = *(void**)((char*)knight + offArchers);
                            if (archerHs) {
                                void* aKlass = *(void**)archerHs;
                                size_t aOffSlots = FieldOffset(aKlass, "m_slots");
                                if (!aOffSlots) aOffSlots = FieldOffset(aKlass, "_slots");
                                size_t aOffLast = FieldOffset(aKlass, "m_lastIndex");
                                if (!aOffLast) aOffLast = FieldOffset(aKlass, "_lastIndex");
                                if (aOffSlots && aOffLast) {
                                    void* aSlotsArr = *(void**)((char*)archerHs + aOffSlots);
                                    int aLastIdx = *(int*)((char*)archerHs + aOffLast);
                                    if (aSlotsArr && aLastIdx > 0) {
                                        char* aBase = (char*)aSlotsArr + 0x20;
                                        for (int as = 0; as < aLastIdx; ++as) {
                                            char* aSlot = aBase + as * 16;
                                            if (*(int*)(aSlot + 0) < 0) continue;
                                            void* archer = *(void**)(aSlot + 8);
                                            if (!archer || !IsUnityObjectAlive(archer)) continue;
                                            int depth = 0;
                                            void* gArgs[2] = { &target, &depth };
                                            il2cpp_runtime_invoke(miSetGuardSide, archer, gArgs, nullptr);
                                        }
                                    }
                                }
                            }
                        }

                        if (offFsm && miGoToState) {
                            void* fsm = *(void**)((char*)knight + offFsm);
                            if (fsm && IsUnityObjectAlive(fsm)) {
                                void* stArgs[1] = { &stateGoToWall };
                                il2cpp_runtime_invoke(miGoToState, fsm, stArgs, nullptr);
                            }
                        }
                    }
                }
            }
        }

        if (miRankKnights) {
            il2cpp_runtime_invoke(miRankKnights, k, nullptr, nullptr);
        }
        LogAction("SquadRally", LogType::Success, "Balanced squads: %d West / %d East (auto-routing reset)", leftCount, rightCount);
    });
}





