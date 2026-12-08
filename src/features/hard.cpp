#include "hard.h"
#include "config.h"
#include "il2cpp.h"
#include "cheats.h"
#include <cstdio>
#include <cmath>
#include <unordered_map>
#include <utility>

// 1. Crown Stealer Protection
typedef void (*t_PickupLoot)(void* thisPtr, void* loot, const void* mi);
static t_PickupLoot o_PickupLoot = nullptr;

static void hk_PickupLoot(void* thisPtr, void* loot, const void* mi) {
    if (g_isExiting || !g_isGamePlaying) {
        if (o_PickupLoot) o_PickupLoot(thisPtr, loot, mi);
        return;
    }
    if (g_config.noCrownStealing) {
        // Prevent CrownStealer from picking up monarch's crown
        return;
    }
    if (o_PickupLoot) o_PickupLoot(thisPtr, loot, mi);
}

static size_t off_diffMult = 0;
static size_t off_diffBoss = 0;
static size_t off_diffCrush = 0;
static void* s_typeEnemyMgr = nullptr;

static void* s_cachedEnemyMgrInstance = nullptr;
static float s_vanillaDiffMult = -1.0f;
static float s_vanillaDiffBoss = -1.0f;
static float s_vanillaDiffCrush = -1.0f;
static bool s_hasModifiedDiff = false;
static std::unordered_map<void*, std::pair<float, float>> s_portalBaselines;

void ResetHardModeCaches() {
    s_cachedEnemyMgrInstance = nullptr;
    s_vanillaDiffMult = -1.0f;
    s_vanillaDiffBoss = -1.0f;
    s_vanillaDiffCrush = -1.0f;
    s_hasModifiedDiff = false;
    s_portalBaselines.clear();
}

void UpdateHardDifficulty() {
    if (!g_isGamePlaying || g_isExiting) return;

    if (!s_typeEnemyMgr) {
        void* cEnemyMgr = FindClass("Assembly-CSharp", "", "EnemyManager");
        if (cEnemyMgr) {
            s_typeEnemyMgr = il2cpp_type_get_object(il2cpp_class_get_type(cEnemyMgr));
            off_diffMult  = FieldOffset(cEnemyMgr, "difficultyMultiplier");
            off_diffBoss  = FieldOffset(cEnemyMgr, "difficultyMultiplierBosses");
            off_diffCrush = FieldOffset(cEnemyMgr, "difficultyMultiplierBBBCrushers");
        }
    }

    // Locate active EnemyManager
    void* mgr = s_cachedEnemyMgrInstance;
    if (!mgr || !IsUnityObjectAlive(mgr)) {
        mgr = nullptr;
        s_cachedEnemyMgrInstance = nullptr;
        if (s_typeEnemyMgr && fn_FindAll) {
            void* arr = fn_FindAll(s_typeEnemyMgr, mi_FindAll);
            if (arr && il2cpp_array_length(arr) > 0) {
                void** items = (void**)((char*)arr + 0x20);
                if (items[0] && IsUnityObjectAlive(items[0])) {
                    mgr = items[0];
                    s_cachedEnemyMgrInstance = mgr;
                }
            }
        }
    }

    if (!mgr) return;

    // Capture vanilla baseline on first encounter or island transition
    if (s_vanillaDiffMult < 0.0f) {
        if (off_diffMult)  s_vanillaDiffMult  = *(float*)((char*)mgr + off_diffMult);
        if (off_diffBoss)  s_vanillaDiffBoss  = *(float*)((char*)mgr + off_diffBoss);
        if (off_diffCrush) s_vanillaDiffCrush = *(float*)((char*)mgr + off_diffCrush);
    }

    bool customThreatRequested = (std::abs(g_config.directorThreatMult - 1.0f) > 0.05f) ||
                                 (std::abs(g_config.waveMultiplier - 1.0f) > 0.05f);

    if (!customThreatRequested) {
        // Restore vanilla multipliers if we previously changed them, then do nothing
        if (s_hasModifiedDiff && s_vanillaDiffMult >= 0.0f) {
            if (off_diffMult)  *(float*)((char*)mgr + off_diffMult)  = s_vanillaDiffMult;
            if (off_diffBoss)  *(float*)((char*)mgr + off_diffBoss)  = s_vanillaDiffBoss;
            if (off_diffCrush) *(float*)((char*)mgr + off_diffCrush) = s_vanillaDiffCrush;
            s_hasModifiedDiff = false;
        }
        return;
    }

    // If game is in Peaceful mode (vanilla multiplier is 0), NEVER spawn enemies or boost threat!
    if (s_vanillaDiffMult <= 0.001f) {
        if (off_diffMult)  *(float*)((char*)mgr + off_diffMult)  = 0.0f;
        if (off_diffBoss)  *(float*)((char*)mgr + off_diffBoss)  = 0.0f;
        if (off_diffCrush) *(float*)((char*)mgr + off_diffCrush) = 0.0f;
        return;
    }

    float threatFactor = g_config.directorThreatMult > 0.05f ? g_config.directorThreatMult : 1.0f;
    float waveFactor = g_config.waveMultiplier > 0.05f ? g_config.waveMultiplier : 1.0f;
    float combinedThreat = threatFactor * waveFactor;

    // Scale RELATIVE to the player's selected game difficulty (Easy, Normal, Hard, Cursed)
    if (off_diffMult)  *(float*)((char*)mgr + off_diffMult)  = s_vanillaDiffMult * combinedThreat;
    if (off_diffBoss)  *(float*)((char*)mgr + off_diffBoss)  = s_vanillaDiffBoss * combinedThreat;
    if (off_diffCrush) *(float*)((char*)mgr + off_diffCrush) = s_vanillaDiffCrush * combinedThreat;
    s_hasModifiedDiff = true;
}

// 3. Portal Spawn Rate
static size_t off_portalInterval = 0;
static size_t off_portalDefense = 0;
typedef void (*t_PortalUpdate)(void* thisPtr, const void* mi);
static t_PortalUpdate o_PortalUpdate = nullptr;

static void hk_PortalUpdate(void* thisPtr, const void* mi) {
    if (g_isExiting || !g_isGamePlaying) {
        if (o_PortalUpdate) o_PortalUpdate(thisPtr, mi);
        return;
    }
    bool customPortalRate = (g_config.portalSpawnRate > 0.05f && std::abs(g_config.portalSpawnRate - 1.0f) > 0.01f);
    if (!customPortalRate && s_portalBaselines.empty()) {
        if (o_PortalUpdate) o_PortalUpdate(thisPtr, mi);
        return;
    }
    if (IsUnityObjectAlive(thisPtr)) {
        if (customPortalRate) {
            if (s_portalBaselines.size() > 64) {
                for (auto it = s_portalBaselines.begin(); it != s_portalBaselines.end(); ) {
                    if (!it->first || !IsUnityObjectAlive(it->first)) it = s_portalBaselines.erase(it);
                    else ++it;
                }
            }
            auto& base = s_portalBaselines[thisPtr];
            if (off_portalInterval) {
                float cur = *(float*)((char*)thisPtr + off_portalInterval);
                if (base.first == 0.0f && cur > 0.0f) base.first = cur;
                if (base.first > 0.0f) {
                    *(float*)((char*)thisPtr + off_portalInterval) = base.first / g_config.portalSpawnRate;
                }
            }
            if (off_portalDefense) {
                float curD = *(float*)((char*)thisPtr + off_portalDefense);
                if (base.second == 0.0f && curD > 0.0f) base.second = curD;
                if (base.second > 0.0f) {
                    *(float*)((char*)thisPtr + off_portalDefense) = base.second / g_config.portalSpawnRate;
                }
            }
        } else {
            // Restore all live portals in one shot and clear map so future frames exit in O(1)
            for (auto& kv : s_portalBaselines) {
                if (!kv.first || !IsUnityObjectAlive(kv.first)) continue;
                if (off_portalInterval && kv.second.first > 0.0f) {
                    *(float*)((char*)kv.first + off_portalInterval) = kv.second.first;
                }
                if (off_portalDefense && kv.second.second > 0.0f) {
                    *(float*)((char*)kv.first + off_portalDefense) = kv.second.second;
                }
            }
            s_portalBaselines.clear();
        }
    }
    if (o_PortalUpdate) o_PortalUpdate(thisPtr, mi);
}

// 4. Greed Queen HP Scaling
typedef void (*t_QueenAwake)(void* thisPtr, const void* mi);
static t_QueenAwake o_QueenAwake = nullptr;
static void* g_typeDamageable = nullptr;
static size_t off_dmgInitHp = 0, off_dmgHp = 0;

static void hk_QueenAwake(void* thisPtr, const void* mi) {
    if (o_QueenAwake) o_QueenAwake(thisPtr, mi);
    if (g_isExiting || !g_isGamePlaying) return;
    if (thisPtr && g_config.greedQueenHPScale > 0.1f && g_config.greedQueenHPScale != 1.0f) {
        if (fn_get_gameObject && fn_GetComponent && g_typeDamageable) {
            void* go = fn_get_gameObject(thisPtr, mi_get_gameObject);
            if (go) {
                void* dmg = fn_GetComponent(go, g_typeDamageable, mi_GetComponent);
                if (dmg && off_dmgInitHp && off_dmgHp) {
                    int hp = *(int*)((char*)dmg + off_dmgInitHp);
                    if (hp > 0) {
                        int scaled = (int)(hp * g_config.greedQueenHPScale + 0.5f);
                        *(int*)((char*)dmg + off_dmgInitHp) = scaled;
                        *(int*)((char*)dmg + off_dmgHp) = scaled;
                    }
                }
            }
        }
    }
}

void InitHardFeatures() {
    // CrownStealer
    void* cStealer = FindClass("Assembly-CSharp", "", "CrownStealer");
    if (cStealer) {
        HookMethod(cStealer, "PickupLoot", 1, (void*)hk_PickupLoot, (void**)&o_PickupLoot);
    }

    // EnemyManager - Wave Size & Threat (Direct field updates, no hooking)
    void* cEnemyMgr = FindClass("Assembly-CSharp", "", "EnemyManager");
    if (cEnemyMgr) {
        s_typeEnemyMgr = il2cpp_type_get_object(il2cpp_class_get_type(cEnemyMgr));
        off_diffMult  = FieldOffset(cEnemyMgr, "difficultyMultiplier");
        off_diffBoss  = FieldOffset(cEnemyMgr, "difficultyMultiplierBosses");
        off_diffCrush = FieldOffset(cEnemyMgr, "difficultyMultiplierBBBCrushers");
        Log("HardMode: EnemyManager fields initialized (diffMult=0x%zx, diffBoss=0x%zx, diffCrush=0x%zx)",
            off_diffMult, off_diffBoss, off_diffCrush);
    }

    // Portal
    void* cPortal = FindClass("Assembly-CSharp", "", "Portal");
    if (cPortal) {
        off_portalInterval = FieldOffset(cPortal, "_spawnInterval");
        off_portalDefense  = FieldOffset(cPortal, "defenseSpawnCooldown");
        HookMethod(cPortal, "Update", 0, (void*)hk_PortalUpdate, (void**)&o_PortalUpdate);
        Log("HardMode: Portal hook installed (spawnInterval=0x%zx, defenseCooldown=0x%zx)",
            off_portalInterval, off_portalDefense);
    }

    // GreedQueen HP
    void* cQueen = FindClass("Assembly-CSharp", "", "GreedQueen");
    void* cDmg = FindClass("Assembly-CSharp", "", "Damageable");
    if (cDmg && il2cpp_class_get_type && il2cpp_type_get_object) {
        g_typeDamageable = il2cpp_type_get_object(il2cpp_class_get_type(cDmg));
        off_dmgInitHp = FieldOffset(cDmg, "initialHitPoints");
        off_dmgHp     = FieldOffset(cDmg, "hitPoints");
    }
    if (cQueen) {
        HookMethod(cQueen, "Awake", 0, (void*)hk_QueenAwake, (void**)&o_QueenAwake);
    }
}

void SetWaveMultiplier(float mult) {
    g_config.waveMultiplier = mult;
    Log("HardMode: Wave multiplier set to %.2fx", mult);
}

void SetEnemySpeedMultiplier(float mult) {
    g_config.enemySpeedMultiplier = mult;
    Log("HardMode: Enemy speed multiplier set to %.2fx", mult);
}
