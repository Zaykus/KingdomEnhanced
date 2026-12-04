#include "spawner.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "il2cpp.h"
#include "cheats.h"
#include "config.h"

typedef void* (*t_GetCharacterByTag)(void* holder, void* tag, const void* mi);
static t_GetCharacterByTag fn_GetCharByTag = nullptr;
static void* mi_GetCharByTag = nullptr;

typedef void* (*t_GetEnemyPrefab)(void* enemyMgr, int enemyType, const void* mi);
static t_GetEnemyPrefab fn_GetEnemyPrefab = nullptr;
static void* mi_GetEnemyPrefab = nullptr;

static void* g_typeManagers = nullptr;
static size_t off_mgrHolder = 0, off_mgrWorld = 0, off_mgrKingdom = 0, off_mgrEnemies = 0;
static size_t off_worldGameLayer = 0, off_kCampfire = 0;

static size_t off_holderHermits = 0, off_holderCharList = 0, off_holderTagPairs = 0, off_hermitType = 0;

static bool EnsureSpawnerInited() {
    static bool inited = false;
    if (inited) return true;

    void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
    if (!cMgr) return false;
    g_typeManagers = il2cpp_type_get_object(il2cpp_class_get_type(cMgr));

    off_mgrHolder  = FieldOffset(cMgr, "holder");
    off_mgrWorld   = FieldOffset(cMgr, "world");
    off_mgrKingdom = FieldOffset(cMgr, "kingdom");
    off_mgrEnemies = FieldOffset(cMgr, "enemies");
    if (!off_mgrEnemies) off_mgrEnemies = FieldOffset(cMgr, "_enemies");

    void* cWorld = FindClass("Assembly-CSharp", "", "World");
    if (cWorld) {
        off_worldGameLayer = FieldOffset(cWorld, "<gameLayer>k__BackingField");
        if (!off_worldGameLayer) off_worldGameLayer = FieldOffset(cWorld, "gameLayer");
        if (!off_worldGameLayer) off_worldGameLayer = FieldOffset(cWorld, "_gameLayer");
    }

    void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
    if (cKingdom) {
        off_kCampfire = FieldOffset(cKingdom, "campfirePosition");
        if (!off_kCampfire) off_kCampfire = FieldOffset(cKingdom, "<campfirePosition>k__BackingField");
        if (!off_kCampfire) off_kCampfire = FieldOffset(cKingdom, "_campfireWorldPosition");
        if (!off_kCampfire) off_kCampfire = FieldOffset(cKingdom, "campfire");
    }

    void* cHolder = FindClass("Assembly-CSharp", "", "Holder");
    if (cHolder) {
        mi_GetCharByTag = FindMethod(cHolder, "GetCharacterByTag", 1);
        fn_GetCharByTag = (t_GetCharacterByTag)MethodPtr(mi_GetCharByTag);
        off_holderHermits = FieldOffset(cHolder, "hermits");
        off_holderCharList = FieldOffset(cHolder, "charactersList");
        off_holderTagPairs = FieldOffset(cHolder, "tagCharacterPairs");
    }

    void* cH = FindClass("Assembly-CSharp", "", "Hermit");
    if (cH) {
        off_hermitType = FieldOffset(cH, "_hermitType");
    }

    void* cEM = FindClass("Assembly-CSharp", "", "EnemyManager");
    if (cEM) {
        mi_GetEnemyPrefab = FindMethod(cEM, "GetPrefab", 1);
        if (mi_GetEnemyPrefab) fn_GetEnemyPrefab = (t_GetEnemyPrefab)MethodPtr(mi_GetEnemyPrefab);
    }

    inited = (g_typeManagers && off_mgrHolder && fn_SpawnGO);
    return inited;
}

static std::string Il2CppStrToAscii(void* ilStr) {
    if (!ilStr) return "";
    int len = *(int*)((char*)ilStr + 0x10);
    if (len <= 0 || len >= 256) return "";
    const wchar_t* w = (const wchar_t*)((char*)ilStr + 0x14);
    std::string out;
    out.reserve(len);
    for (int i = 0; i < len; i++) out += (char)w[i];
    return out;
}

static bool ComponentHasTag(void* comp, const char* tag) {
    if (!comp || !tag || !IsUnityObjectAlive(comp)) return false;
    void* cComp = FindClass("UnityEngine.CoreModule", "UnityEngine", "Component");
    static void* mi_get_tag = nullptr;
    if (!mi_get_tag && cComp) mi_get_tag = FindMethod(cComp, "get_tag", 0);
    if (!mi_get_tag || !MethodPtr(mi_get_tag)) return false;
    typedef void* (*t_GetTag)(void*, const void*);
    void* s = ((t_GetTag)MethodPtr(mi_get_tag))(comp, mi_get_tag);
    return Il2CppStrToAscii(s) == tag;
}

static void* FindCharacterByTag(void* holder, const char* tag, bool checkListsFallback) {
    if (!holder || !tag || !IsUnityObjectAlive(holder)) return nullptr;

    // 1. Prefer Holder.tagCharacterPairs Dictionary without triggering GetCharacterByTag's LogError spam
    if (off_holderTagPairs) {
        void* dict = *(void**)((char*)holder + off_holderTagPairs);
        if (dict) {
            void* cDict = *(void**)dict;
            void* miContains = cDict ? FindMethod(cDict, "ContainsKey", 1) : nullptr;
            void* tagStr = il2cpp_string_new(tag);
            if (miContains && tagStr && MethodPtr(miContains)) {
                void* args[1] = { tagStr };
                void* exc = nullptr;
                void* res = il2cpp_runtime_invoke(miContains, dict, args, &exc);
                if (!exc && res && *(bool*)il2cpp_object_unbox(res)) {
                    if (fn_GetCharByTag) {
                        void* ch = fn_GetCharByTag(holder, tagStr, mi_GetCharByTag);
                        if (ch && IsUnityObjectAlive(ch)) return ch;
                    }
                }
            }
        }
    }

    if (!checkListsFallback) return nullptr;

    // 2. Fallback: scan Holder.charactersList directly
    if (off_holderCharList) {
        void* list = *(void**)((char*)holder + off_holderCharList);
        if (list) {
            void* cList = *(void**)list;
            size_t offItems = cList ? FieldOffset(cList, "_items") : 0;
            size_t offSize  = cList ? FieldOffset(cList, "_size")  : 0;
            if (offItems && offSize) {
                void* arr = *(void**)((char*)list + offItems);
                int sz = *(int*)((char*)list + offSize);
                if (arr && sz > 0 && sz < 256) {
                    void** items = (void**)((char*)arr + 0x20);
                    for (int i = 0; i < sz; i++) {
                        if (items[i] && ComponentHasTag(items[i], tag)) return items[i];
                    }
                }
            }
        }
    }

    // 3. Fallback: scan BiomeHolder.Inst.curBiomeAssets.uniqueCharacters directly
    void* cBH = FindClass("Assembly-CSharp", "", "BiomeHolder");
    if (cBH) {
        void* bhInst = nullptr;
        void* pParent = il2cpp_class_get_parent(cBH);
        void* fInst = pParent ? FindField(pParent, "_inst") : nullptr;
        if (!fInst && pParent) fInst = FindField(pParent, "inst");
        if (fInst) il2cpp_field_static_get_value(fInst, &bhInst);
        if (!bhInst) {
            void* miGetInst = FindMethod(cBH, "get_Inst", 0);
            if (!miGetInst && pParent) miGetInst = FindMethod(pParent, "get_Inst", 0);
            if (miGetInst) {
                void* exc = nullptr;
                bhInst = il2cpp_runtime_invoke(miGetInst, nullptr, nullptr, &exc);
                if (exc) bhInst = nullptr;
            }
        }
        if (bhInst && IsUnityObjectAlive(bhInst)) {
            size_t offCur = FieldOffset(cBH, "<curBiomeAssets>k__BackingField");
            if (!offCur) offCur = FieldOffset(cBH, "curBiomeAssets");
            if (!offCur) offCur = FieldOffset(cBH, "_curBiomeAssets");
            void* assets = offCur ? *(void**)((char*)bhInst + offCur) : nullptr;
            if (assets && IsUnityObjectAlive(assets)) {
                void* cBA = *(void**)assets;
                size_t offUniq = cBA ? FieldOffset(cBA, "uniqueCharacters") : 0;
                void* uCol = offUniq ? *(void**)((char*)assets + offUniq) : nullptr;
                if (uCol) {
                    void* cUniq = *(void**)uCol;
                    size_t offListItems = cUniq ? FieldOffset(cUniq, "_items") : 0;
                    size_t offListSize  = cUniq ? FieldOffset(cUniq, "_size")  : 0;
                    void* arr = (offListItems && offListSize) ? *(void**)((char*)uCol + offListItems) : uCol;
                    int cnt = (offListItems && offListSize) ? *(int*)((char*)uCol + offListSize)
                                                            : (int)il2cpp_array_length(uCol);
                    if (arr && cnt > 0 && cnt < 128) {
                        void** items = (void**)((char*)arr + 0x20);
                        for (int i = 0; i < cnt; i++) {
                            if (items[i] && ComponentHasTag(items[i], tag)) return items[i];
                        }
                    }
                }
            }
        }
    }

    return nullptr;
}

static void* FindPrefabFallback(const char* name) {
    if (!name) return nullptr;
    void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    if (!cGO) return nullptr;

    void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
    void* miResFind = cRes ? FindMethod(cRes, "FindObjectsOfTypeAll", 1) : nullptr;
    t_FindObjectsOfTypeAll fnResFind = miResFind ? (t_FindObjectsOfTypeAll)MethodPtr(miResFind) : fn_FindAll;
    if (!miResFind) miResFind = mi_FindAll;
    if (!fnResFind) return nullptr;

    void* arr = fnResFind(il2cpp_type_get_object(il2cpp_class_get_type(cGO)), miResFind);
    if (!arr) return nullptr;
    unsigned n = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);

    void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
    typedef void* (*t_GetName)(void*, const void*);
    static t_GetName fn_GetName = nullptr;
    static void* mi_GetName = nullptr;
    if (!fn_GetName && cObj) {
        mi_GetName = FindMethod(cObj, "get_name", 0);
        fn_GetName = (t_GetName)MethodPtr(mi_GetName);
    }
    if (!fn_GetName) return nullptr;

    for (unsigned i = 0; i < n; i++) {
        if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
        void* str = fn_GetName(items[i], mi_GetName);
        if (str) {
            const wchar_t* wstr = (const wchar_t*)((char*)str + 0x14);
            int slen = *(int*)((char*)str + 0x10);
            if (slen > 0 && slen < 128) {
                std::string s;
                s.reserve(slen);
                for (int k = 0; k < slen; k++) s += (char)wstr[k];
                if (s == name || s.find(name) != std::string::npos) {
                    return items[i];
                }
            }
        }
    }
    return nullptr;
}

static bool DoSpawnUnit(const char* tag, int amount, bool atCampfire) {
    EnsureAttached();
    if (!EnsureSpawnerInited() || !fn_FindAll) {
        Log("SpawnUnit: spawner components not ready");
        return false;
    }

    void* arr = fn_FindAll(g_typeManagers, mi_FindAll);
    if (!arr) return false;

    unsigned count = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    void* mgr = nullptr;
    for (unsigned i = 0; i < count && !mgr; i++) {
        if (!items[i]) continue;
        void* g = fn_get_gameObject(items[i], mi_get_gameObject);
        if (g && fn_ActiveInHier(g, mi_ActiveInHier)) mgr = items[i];
    }
    if (!mgr) return false;

    void* holder  = off_mgrHolder  ? *(void**)((char*)mgr + off_mgrHolder)  : nullptr;
    void* world   = off_mgrWorld   ? *(void**)((char*)mgr + off_mgrWorld)   : nullptr;
    void* kingdom = off_mgrKingdom ? *(void**)((char*)mgr + off_mgrKingdom) : nullptr;
    if (!IsUnityObjectAlive(holder) || !IsUnityObjectAlive(kingdom)) return false;

    void* parent = (world && IsUnityObjectAlive(world) && off_worldGameLayer) ? *(void**)((char*)world + off_worldGameLayer) : nullptr;
    if (parent && !IsUnityObjectAlive(parent)) parent = nullptr;

    float campfireX = 0.0f;
    bool hasCampfire = false;
    if (off_kCampfire) {
        campfireX = *(float*)((char*)kingdom + off_kCampfire);
        if (campfireX > -2500.0f && campfireX < 2500.0f && !std::isnan(campfireX) && !std::isinf(campfireX)) {
            hasCampfire = true;
        }
    }

    Vector3 playerPos{ 0.0f, 1.0f, 1.0f };
    void* player = GetCurrentPlayer();
    if (player && fn_get_transform && fn_get_position) {
        void* tr = fn_get_transform(player, mi_get_transform);
        if (tr) {
            playerPos = fn_get_position(tr, mi_get_position);
        }
    }

    void* prefabGO = nullptr;
    void* character = FindCharacterByTag(holder, tag, true);
    if (character && IsUnityObjectAlive(character)) {
        prefabGO = fn_get_gameObject(character, mi_get_gameObject);
    }
    if (!prefabGO && fn_GetCharByTag) {
        void* tagStr = il2cpp_string_new(tag);
        character = tagStr ? fn_GetCharByTag(holder, tagStr, mi_GetCharByTag) : nullptr;
        if (character && IsUnityObjectAlive(character)) prefabGO = fn_get_gameObject(character, mi_get_gameObject);
    }
    if (!prefabGO) {
        prefabGO = FindPrefabFallback(tag);
    }

    if (!prefabGO || !IsUnityObjectAlive(prefabGO)) {
        LogAction("SpawnUnit", LogType::Error, "Failed: Prefab tag '%s' not found", tag);
        return false;
    }

    if (amount < 1) amount = 1;
    if (amount > 50) amount = 50;

    int spawnedCount = 0;
    for (int i = 0; i < amount; i++) {
        Vector3 spawnPos = playerPos;
        if (atCampfire && hasCampfire) {
            spawnPos.x = campfireX + ((rand() % 600) - 300) / 100.0f;
            spawnPos.y = playerPos.y;
            spawnPos.z = playerPos.z;
        } else {
            spawnPos.x = playerPos.x + ((rand() % 400) - 200) / 100.0f;
            spawnPos.y = playerPos.y;
            spawnPos.z = playerPos.z;
        }

        Quaternion rot{ 0, 0, 0, 1 };
        void* spawned = fn_SpawnGO(prefabGO, spawnPos, rot, parent, true, true, false, mi_SpawnGO);
        if (!spawned) {
            spawned = fn_SpawnGO(prefabGO, spawnPos, rot, parent, false, false, true, mi_SpawnGO);
        }
        if (spawned) {
            spawnedCount++;
            if (strcmp(tag, "Knight") == 0) {
                extern int g_activeKnightSide;
                void* cKnight = FindClass("Assembly-CSharp", "", "Knight");
                if (cKnight && mi_GetComponent) {
                    void* kComp = fn_GetComponent(spawned, il2cpp_type_get_object(il2cpp_class_get_type(cKnight)), mi_GetComponent);
                    if (kComp) {
                        int targetSide = (g_activeKnightSide != 0) ? g_activeKnightSide : ((spawnPos.x < (hasCampfire ? campfireX : 0.0f)) ? -1 : 1);
                        void* miSetSide = FindMethod(cKnight, "set_side", 1);
                        if (miSetSide) {
                            void* sArgs[1] = { &targetSide };
                            il2cpp_runtime_invoke(miSetSide, kComp, sArgs, nullptr);
                        }
                        size_t offDist = FieldOffset(cKnight, "_distanceFromWall");
                        if (offDist) *(float*)((char*)kComp + offDist) = 0.0f;
                        size_t offRet = FieldOffset(cKnight, "returnToWallTime");
                        if (offRet) *(float*)((char*)kComp + offRet) = 0.0f;

                        void* fGoToWall = FindField(cKnight, "GoToWall");
                        int stateGoToWall = 1;
                        if (fGoToWall && il2cpp_field_static_get_value) {
                            il2cpp_field_static_get_value(fGoToWall, &stateGoToWall);
                        }
                        void* cStateMachine = FindClass("Assembly-CSharp", "", "StateMachine");
                        void* miGoToState = cStateMachine ? FindMethod(cStateMachine, "GoToState", 1) : nullptr;
                        size_t offFsm = FieldOffset(cKnight, "_fsm");
                        if (offFsm && miGoToState) {
                            void* fsm = *(void**)((char*)kComp + offFsm);
                            if (fsm) {
                                void* fArgs[1] = { &stateGoToWall };
                                il2cpp_runtime_invoke(miGoToState, fsm, fArgs, nullptr);
                            }
                        }
                    }
                }
            }
        }
    }

    if (spawnedCount > 0 && strcmp(tag, "Knight") == 0) {
        void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
        void* miInst = cMgr ? FindMethod(cMgr, "get_Inst", 0) : nullptr;
        void* mgr = (miInst && MethodPtr(miInst)) ? ((void* (*)(const void*))MethodPtr(miInst))(miInst) : nullptr;
        if (mgr) {
            size_t s_offK = FieldOffset(cMgr, "kingdom");
            if (!s_offK) s_offK = FieldOffset(cMgr, "<kingdom>k__BackingField");
            void* k = s_offK ? *(void**)((char*)mgr + s_offK) : nullptr;
            if (k) {
                void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
                void* miRankKnights = cKingdom ? FindMethod(cKingdom, "RankKnights", 0) : nullptr;
                if (miRankKnights) il2cpp_runtime_invoke(miRankKnights, k, nullptr, nullptr);
            }
        }
    }

    if (spawnedCount > 0) {
        LogAction("SpawnUnit", LogType::Success, "Spawned %d '%s' unit(s) at %s (x=%.1f)",
            spawnedCount, tag, (atCampfire && hasCampfire) ? "campfire" : "player", (atCampfire && hasCampfire) ? campfireX : playerPos.x);
    } else {
        LogAction("SpawnUnit", LogType::Error, "Failed to spawn '%s' (SpawnGO returned null)", tag);
    }
    return spawnedCount > 0;
}

bool SpawnUnit(const char* tag, int amount, bool atCampfire) {
    std::string sTag = tag ? tag : "";
    QueueAction([sTag, amount, atCampfire]() {
        DoSpawnUnit(sTag.c_str(), amount, atCampfire);
    });
    return true;
}

static void* GetHolderInstance() {
    static void* s_cMgr = nullptr;
    static void* s_mi_get_Inst = nullptr;
    if (!EnsureSpawnerInited()) return nullptr;
    if (!s_cMgr) s_cMgr = FindClass("Assembly-CSharp", "", "Managers");
    if (!s_mi_get_Inst && s_cMgr) s_mi_get_Inst = FindMethod(s_cMgr, "get_Inst", 0);
    if (s_mi_get_Inst) {
        typedef void* (*t_get_Inst)(const void*);
        void* mgr = ((t_get_Inst)MethodPtr(s_mi_get_Inst))(s_mi_get_Inst);
        if (mgr && IsUnityObjectAlive(mgr) && off_mgrHolder) {
            void* h = *(void**)((char*)mgr + off_mgrHolder);
            if (h && IsUnityObjectAlive(h)) return h;
        }
    }
    return nullptr;
}

static int HermitNameToType(const char* name) {
    if (!name) return -1;
    if (strstr(name, "Horse") || strstr(name, "Stable")) return 0;
    if (strstr(name, "Horn")) return 1;
    if (strstr(name, "Ballista")) return 2;
    if (strstr(name, "Baker") || strstr(name, "Bakery")) return 3;
    if (strstr(name, "Knight") || strstr(name, "Warrior")) return 4;
    if (strstr(name, "Persephone")) return 5;
    if (strstr(name, "Fire")) return 6;
    if (strstr(name, "Demolisher")) return 7;
    return -1;
}

static void* GetHermitPrefab(int targetType) {
    if (targetType < 0) return nullptr;
    void* holder = GetHolderInstance();
    if (!holder || !off_holderHermits) return nullptr;
    void* hermitsArr = *(void**)((char*)holder + off_holderHermits);
    if (!hermitsArr) return nullptr;
    unsigned count = il2cpp_array_length(hermitsArr);
    void** items = (void**)((char*)hermitsArr + 0x20);

    for (unsigned i = 0; i < count; i++) {
        if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
        int t = -1;
        if (off_hermitType) {
            t = *(int*)((char*)items[i] + off_hermitType);
        }
        if (t == targetType) {
            if (fn_get_gameObject) return fn_get_gameObject(items[i], mi_get_gameObject);
            return items[i];
        }
    }
    return nullptr;
}

static SRWLOCK s_availLock = SRWLOCK_INIT;
static std::unordered_map<std::string, bool> s_unitAvailMap;
static std::unordered_map<std::string, bool> s_hermitAvailMap;
static std::unordered_set<int> s_existingSteedTypes;

static int NormalizeSteedType(int stType) {
    switch (stType) {
        case 9:  return 8;  // P2Default -> P1Default
        case 17: return 13; // P2Wolf -> P1Wolf
        case 18: return 1;  // P2Griffin -> P1Griffin
        case 19: return 7;  // P2Warhorse -> P1Warhorse
        case 20: return 5;  // P2Stag -> Stag
        case 23:
        case 28: return 3;  // Reindeer_Norselands / P2 -> Reindeer
        case 27: return 25; // P2Kelpie -> Kelpie
        case 33: return 32; // TheChariotNight -> TheChariotDay
        default: return stType;
    }
}

static int MountNameToSteedType(const char* mountName) {
    if (!mountName) return -1;
    if (_stricmp(mountName, "Bear") == 0 || _stricmp(mountName, "Great Bear") == 0) return 0;
    if (_stricmp(mountName, "Griffin") == 0) return 1;
    if (_stricmp(mountName, "Lizard") == 0 || _stricmp(mountName, "Fire Lizard") == 0) return 2;
    if (_stricmp(mountName, "Reindeer") == 0) return 3;
    if (_stricmp(mountName, "Undead Steed") == 0 || _stricmp(mountName, "Spookyhorse") == 0) return 4;
    if (_stricmp(mountName, "Stag") == 0 || _stricmp(mountName, "Great Stag") == 0) return 5;
    if (_stricmp(mountName, "Unicorn") == 0) return 6;
    if (_stricmp(mountName, "Warhorse") == 0) return 7;
    if (_stricmp(mountName, "Horse Regular") == 0 || _stricmp(mountName, "Default Horse") == 0) return 8;
    if (_stricmp(mountName, "Horse Stamina") == 0 || _stricmp(mountName, "Stamina Horse") == 0) return 10;
    if (_stricmp(mountName, "Horse Burst") == 0 || _stricmp(mountName, "Burst Horse") == 0) return 11;
    if (_stricmp(mountName, "Horse Fast") == 0 || _stricmp(mountName, "Swift Horse") == 0) return 12;
    if (_stricmp(mountName, "Wolf") == 0 || _stricmp(mountName, "Dire Wolf") == 0) return 13;
    if (_stricmp(mountName, "Stag Beetle") == 0 || _stricmp(mountName, "Beetle") == 0) return 14;
    if (_stricmp(mountName, "Golem") == 0) return 15;
    if (_stricmp(mountName, "Gamigin") == 0) return 16;
    if (_stricmp(mountName, "Golden Boar") == 0 || _stricmp(mountName, "Boar") == 0 || _stricmp(mountName, "Gullinbursti") == 0) return 21;
    if (_stricmp(mountName, "Sleipnir") == 0) return 22;
    if (_stricmp(mountName, "Cat Cart") == 0 || _stricmp(mountName, "Catcart") == 0) return 24;
    if (_stricmp(mountName, "Kelpie") == 0) return 25;
    if (_stricmp(mountName, "Day & Night Horse") == 0 || _stricmp(mountName, "DayNight") == 0) return 26;
    if (_stricmp(mountName, "Hippocampus") == 0) return 29;
    if (_stricmp(mountName, "Cerberus") == 0) return 30;
    if (_stricmp(mountName, "Spider") == 0) return 31;
    if (_stricmp(mountName, "Sun Chariot") == 0 || _stricmp(mountName, "Chariot") == 0) return 32;
    if (_stricmp(mountName, "Pegasus") == 0) return 34;
    if (_stricmp(mountName, "Donkey") == 0) return 35;
    if (_stricmp(mountName, "Molossian Hound") == 0 || _stricmp(mountName, "Hound") == 0) return 36;
    if (_stricmp(mountName, "Chimera") == 0) return 37;
    if (_stricmp(mountName, "Rainbow Pony") == 0) return 38;
    if (_stricmp(mountName, "Camel") == 0) return 39;
    if (_stricmp(mountName, "Crocodile") == 0) return 40;
    if (_stricmp(mountName, "Black Cat") == 0 || _stricmp(mountName, "Large Black Cat") == 0 || _stricmp(mountName, "LargeBlackCat") == 0) return 41;
    if (_stricmp(mountName, "Scarab") == 0) return 42;
    if (_stricmp(mountName, "Scorpion") == 0) return 43;
    if (_stricmp(mountName, "Egypt Chariot") == 0 || _stricmp(mountName, "ChariotEgypt") == 0 || _stricmp(mountName, "Egyptian Chariot") == 0) return 44;
    if (_stricmp(mountName, "Skeleton Horse") == 0 || _stricmp(mountName, "SkeletonHorse") == 0) return 45;
    return -1;
}

static int InferSteedTypeFromObject(void* steed, void* go, void* mi_get_steedType, size_t off_steedType, void* fn_GetName_ptr, void* mi_GetName) {
    int stType = -1;
    if (mi_get_steedType && MethodPtr(mi_get_steedType)) {
        typedef int (*t_get_type)(void*, const void*);
        stType = ((t_get_type)MethodPtr(mi_get_steedType))(steed, mi_get_steedType);
    } else if (off_steedType) {
        stType = *(int*)((char*)steed + off_steedType);
    }
    stType = NormalizeSteedType(stType);
    if (stType >= 0 && stType <= 45) return stType;

    // Fallback to GameObject name if steedType was -1 (INVALID)
    if (go && fn_GetName_ptr && mi_GetName) {
        typedef void* (*t_GetName)(void*, const void*);
        void* str = ((t_GetName)fn_GetName_ptr)(go, mi_GetName);
        if (str) {
            const wchar_t* wstr = (const wchar_t*)((char*)str + 0x14);
            int slen = *(int*)((char*)str + 0x10);
            if (slen > 0 && slen < 128) {
                std::string rawName;
                rawName.reserve(slen);
                for (int k = 0; k < slen; k++) rawName += (char)wstr[k];

                if (rawName.find("Horse Stamina") != std::string::npos || rawName.find("HorseStamina") != std::string::npos) return 10;
                if (rawName.find("Horse Fast") != std::string::npos || rawName.find("HorseFast") != std::string::npos) return 12;
                if (rawName.find("Horse Burst") != std::string::npos || rawName.find("HorseBurst") != std::string::npos) return 11;
                if (rawName.find("DayNight") != std::string::npos) return 26;
                if (rawName.find("Spooky") != std::string::npos || rawName.find("Undead") != std::string::npos) return 4;
                if (rawName.find("Warhorse") != std::string::npos) return 7;
                if (rawName.find("Skeleton Horse") != std::string::npos || rawName.find("SkeletonHorse") != std::string::npos) return 45;
                if (rawName.find("Griffin") != std::string::npos) return 1;
                if (rawName.find("Bear") != std::string::npos) return 0;
                if (rawName.find("Beetle") != std::string::npos) return 14;
                if (rawName.find("Stag") != std::string::npos) return 5;
                if (rawName.find("Lizard") != std::string::npos) return 2;
                if (rawName.find("Unicorn") != std::string::npos) return 6;
                if (rawName.find("Wolf") != std::string::npos || rawName.find("Fenrir") != std::string::npos) return 13;
                if (rawName.find("Sleipnir") != std::string::npos) return 22;
                if (rawName.find("Kelpie") != std::string::npos) return 25;
                if (rawName.find("Boar") != std::string::npos || rawName.find("Gullinbursti") != std::string::npos) return 21;
                if (rawName.find("Catcart") != std::string::npos || rawName.find("CatCart") != std::string::npos) return 24;
                if (rawName.find("BlackCat") != std::string::npos || rawName.find("LargeBlackCat") != std::string::npos) return 41;
                if (rawName.find("Camel") != std::string::npos) return 39;
                if (rawName.find("Crocodile") != std::string::npos) return 40;
                if (rawName.find("Scarab") != std::string::npos) return 42;
                if (rawName.find("Scorpion") != std::string::npos) return 43;
                if (rawName.find("Chariot Egypt") != std::string::npos || rawName.find("ChariotEgypt") != std::string::npos) return 44;
                if (rawName.find("Cerberus") != std::string::npos) return 30;
                if (rawName.find("Pegasus") != std::string::npos) return 34;
                if (rawName.find("Chimera") != std::string::npos) return 37;
                if (rawName.find("Donkey") != std::string::npos) return 35;
                if (rawName.find("Hippocampus") != std::string::npos) return 29;
                if (rawName.find("Hound") != std::string::npos) return 36;
                if (rawName.find("Spider") != std::string::npos) return 31;
                if (rawName.find("Golem") != std::string::npos) return 15;
                if (rawName.find("Gamigin") != std::string::npos || rawName.find("Bloodstained") != std::string::npos) return 16;
                if (rawName.find("Rainbow") != std::string::npos || rawName.find("Pony") != std::string::npos) return 38;
                if (rawName.find("Reindeer") != std::string::npos) return 3;
                if (rawName.find("Chariot") != std::string::npos) return 32;
                if (rawName.find("Horse") != std::string::npos) return 8;
            }
        }
    }
    return -1;
}

void DeduplicateAndScanMounts() {
    if (g_isExiting || !g_isGamePlaying) return;
    EnsureAttached();

    static void* s_cSteed = nullptr;
    static void* s_typeSteed = nullptr;
    static void* s_mi_get_steedType = nullptr;
    static size_t s_off_steedType = 0;
    static size_t s_off_playerSteed = 0;
    static void* s_mi_Destroy = nullptr;
    static void* s_fn_Destroy = nullptr;
    static void* s_mi_GetName = nullptr;
    static void* s_fn_GetName = nullptr;
    static bool s_steedScanInited = false;

    if (!s_steedScanInited) {
        s_cSteed = FindClass("Assembly-CSharp", "", "Steed");
        if (s_cSteed) {
            s_typeSteed = il2cpp_type_get_object(il2cpp_class_get_type(s_cSteed));
            s_mi_get_steedType = FindMethod(s_cSteed, "get_steedType", 0);
            s_off_steedType = FieldOffset(s_cSteed, "steedType");
            if (!s_off_steedType) s_off_steedType = FieldOffset(s_cSteed, "_steedType");
        }
        void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
        if (cPlayer) {
            s_off_playerSteed = FieldOffset(cPlayer, "_steed");
            if (!s_off_playerSteed) s_off_playerSteed = FieldOffset(cPlayer, "<steed>k__BackingField");
            if (!s_off_playerSteed) s_off_playerSteed = FieldOffset(cPlayer, "steed");
        }
        void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
        if (cObj) {
            s_mi_Destroy = FindMethod(cObj, "Destroy", 1);
            if (s_mi_Destroy) s_fn_Destroy = MethodPtr(s_mi_Destroy);
            s_mi_GetName = FindMethod(cObj, "get_name", 0);
            if (s_mi_GetName) s_fn_GetName = MethodPtr(s_mi_GetName);
        }
        s_steedScanInited = true;
    }

    if (!s_typeSteed || !fn_FindAll) return;

    void* player = GetCurrentPlayer();
    void* riddenSteed = nullptr;
    if (player && IsUnityObjectAlive(player) && s_off_playerSteed) {
        void* st = *(void**)((char*)player + s_off_playerSteed);
        if (st && IsUnityObjectAlive(st)) riddenSteed = st;
    }

    void* arr = fn_FindAll(s_typeSteed, mi_FindAll);
    std::unordered_set<int> presentTypes;
    std::unordered_map<int, void*> keptSteedByType;

    if (arr) {
        unsigned n = il2cpp_array_length(arr);
        void** items = (void**)((char*)arr + 0x20);

        // Pass 1: Always register the player's currently ridden steed first so it is NEVER deleted!
        if (riddenSteed) {
            void* rGo = fn_get_gameObject ? fn_get_gameObject(riddenSteed, mi_get_gameObject) : nullptr;
            if (rGo && IsUnityObjectAlive(rGo) && (!fn_ActiveInHier || fn_ActiveInHier(rGo, mi_ActiveInHier))) {
                int rType = InferSteedTypeFromObject(riddenSteed, rGo, s_mi_get_steedType, s_off_steedType, s_fn_GetName, s_mi_GetName);
                if (rType >= 0) {
                    presentTypes.insert(rType);
                    keptSteedByType[rType] = riddenSteed;
                }
            }
        }

        // Pass 2: Inspect all active steeds in the scene; keep the first of each type and delete any duplicates!
        typedef void (*t_Destroy)(void*, const void*);
        t_Destroy fnDestroy = (t_Destroy)s_fn_Destroy;

        for (unsigned i = 0; i < n; i++) {
            void* steed = items[i];
            if (!steed || !IsUnityObjectAlive(steed)) continue;
            if (steed == riddenSteed) continue; // Already kept in Pass 1

            void* go = fn_get_gameObject ? fn_get_gameObject(steed, mi_get_gameObject) : nullptr;
            if (!go || !IsUnityObjectAlive(go)) continue;
            if (fn_ActiveInHier && !fn_ActiveInHier(go, mi_ActiveInHier)) continue;

            int stType = InferSteedTypeFromObject(steed, go, s_mi_get_steedType, s_off_steedType, s_fn_GetName, s_mi_GetName);
            if (stType < 0) continue;

            auto it = keptSteedByType.find(stType);
            if (it == keptSteedByType.end()) {
                // First instance of this mount type -> keep it
                keptSteedByType[stType] = steed;
                presentTypes.insert(stType);
            } else if (it->second != steed) {
                // Duplicate mount of the same unit type -> destroy the duplicate!
                if (fnDestroy && s_mi_Destroy) {
                    fnDestroy(go, s_mi_Destroy);
                    LogAction("Mounts", LogType::Info, "Removed duplicate mount (SteedType %d) to keep a single instance", stType);
                }
            }
        }
    }

    AcquireSRWLockExclusive(&s_availLock);
    s_existingSteedTypes = std::move(presentTypes);
    ReleaseSRWLockExclusive(&s_availLock);
}

bool IsMountAlreadySpawned(const char* mountName) {
    int targetType = NormalizeSteedType(MountNameToSteedType(mountName));
    if (targetType < 0) return false;
    AcquireSRWLockShared(&s_availLock);
    bool exists = (s_existingSteedTypes.find(targetType) != s_existingSteedTypes.end());
    ReleaseSRWLockShared(&s_availLock);
    return exists;
}

static void* s_lastAvailHolder = nullptr;
static int s_lastAvailBiome = -1;
static ULONGLONG s_lastAvailCheckMs = 0;

void ResetSpawnerCaches() {
    s_lastAvailHolder = nullptr;
    s_lastAvailBiome = -1;
    s_lastAvailCheckMs = 0;
    AcquireSRWLockExclusive(&s_availLock);
    s_unitAvailMap.clear();
    s_hermitAvailMap.clear();
    s_existingSteedTypes.clear();
    ReleaseSRWLockExclusive(&s_availLock);
}

void UpdateSpawnerAvailability() {
    if (g_isExiting || !g_isGamePlaying) return;

    // Only refresh when holder instance or biome changes (e.g., biome/island transition)
    if (!EnsureSpawnerInited() || !fn_GetCharByTag) return;

    void* holder = GetHolderInstance();
    if (!holder || !IsUnityObjectAlive(holder)) return;

    int curBiome = GetActiveBiomeIndex();
    if (holder == s_lastAvailHolder && curBiome == s_lastAvailBiome) return;

    ULONGLONG now = GetTickCount64();
    if (now - s_lastAvailCheckMs < 400) return;
    s_lastAvailCheckMs = now;

    // Wait until Holder.InitializeTagCharacterPairs() has finished populating Peasant + uniqueCharacters
    if (!FindCharacterByTag(holder, "Peasant", false)) {
        return;
    }

    s_lastAvailHolder = holder;
    s_lastAvailBiome = curBiome;

    const char* units[] = {
        "Peasant", "Beggar", "Archer", "Worker", "Farmer",
        "Pikeman", "Knight", "Berserker", "Ninja", "JavelinThrower"
    };

    const char* hermits[] = {
        "Baker", "Ballista", "Stable", "Horn", "Fire", "Warrior", "Persephone", "Demolisher"
    };

    std::unordered_map<std::string, bool> uMap;
    for (int i = 0; i < 10; i++) {
        uMap[units[i]] = (FindCharacterByTag(holder, units[i], true) != nullptr);
    }

    std::unordered_map<std::string, bool> hMap;
    for (const char* h : hermits) {
        int type = HermitNameToType(h);
        bool avail = (type >= 0 && GetHermitPrefab(type) != nullptr);
        hMap[h] = avail;
    }

    AcquireSRWLockExclusive(&s_availLock);
    s_unitAvailMap = std::move(uMap);
    s_hermitAvailMap = std::move(hMap);
    ReleaseSRWLockExclusive(&s_availLock);

    LogVerbose("SPAWN", "Refreshed spawner availability (biome=%d, holder=%p)", curBiome, holder);
    DeduplicateAndScanMounts();
}

bool IsUnitAvailable(const char* tag) {
    if (!tag) return false;
    AcquireSRWLockShared(&s_availLock);
    auto it = s_unitAvailMap.find(tag);
    bool avail = (it != s_unitAvailMap.end()) ? it->second : true;
    ReleaseSRWLockShared(&s_availLock);
    return avail;
}

bool IsHermitAvailable(const char* hermitName) {
    if (!hermitName) return false;
    AcquireSRWLockShared(&s_availLock);
    auto it = s_hermitAvailMap.find(hermitName);
    bool avail = (it != s_hermitAvailMap.end()) ? it->second : true;
    ReleaseSRWLockShared(&s_availLock);
    return avail;
}

static bool DoSpawnHermit(const char* hermitName) {
    EnsureAttached();
    if (!EnsureSpawnerInited()) return false;

    int type = HermitNameToType(hermitName);
    if (type < 0) {
        LogAction("SpawnHermit", LogType::Error, "Unknown hermit type '%s'", hermitName ? hermitName : "null");
        return false;
    }

    void* prefabGO = GetHermitPrefab(type);
    if (!prefabGO || !IsUnityObjectAlive(prefabGO)) {
        LogAction("SpawnHermit", LogType::Error, "Hermit '%s' (type %d) is not available in current campaign", hermitName, type);
        return false;
    }

    Vector3 playerPos{ 0.0f, 1.0f, 1.0f };
    void* player = GetCurrentPlayer();
    if (player && fn_get_transform && fn_get_position) {
        void* tr = fn_get_transform(player, mi_get_transform);
        if (tr) playerPos = fn_get_position(tr, mi_get_position);
    }

    Vector3 spawnPos = playerPos;
    spawnPos.x += 1.5f;

    Quaternion rot{ 0, 0, 0, 1 };
    void* spawned = fn_SpawnGO(prefabGO, spawnPos, rot, nullptr, false, false, true, mi_SpawnGO);
    if (!spawned) {
        spawned = fn_SpawnGO(prefabGO, spawnPos, rot, nullptr, true, true, false, mi_SpawnGO);
    }

    if (spawned) {
        LogAction("SpawnHermit", LogType::Success, "Spawned %s Hermit (type %d) at (%.1f, %.1f)", hermitName, type, spawnPos.x, spawnPos.y);
        return true;
    } else {
        LogAction("SpawnHermit", LogType::Error, "Failed: SpawnGO returned null for %s Hermit", hermitName);
        return false;
    }
}

bool SpawnHermit(const char* hermitName) {
    std::string sName = hermitName ? hermitName : "";
    QueueAction([sName]() {
        DoSpawnHermit(sName.c_str());
    });
    return true;
}

static bool DoSpawnEnemy(int enemyType, int amount) {
    EnsureAttached();
    if (!EnsureSpawnerInited() || !fn_FindAll) {
        Log("SpawnEnemy: spawner not ready");
        return false;
    }

    void* arr = fn_FindAll(g_typeManagers, mi_FindAll);
    if (!arr) return false;
    unsigned count = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    void* mgr = nullptr;
    for (unsigned i = 0; i < count && !mgr; i++) {
        if (!items[i]) continue;
        void* g = fn_get_gameObject(items[i], mi_get_gameObject);
        if (g && fn_ActiveInHier(g, mi_ActiveInHier)) mgr = items[i];
    }
    if (!mgr) return false;

    if (!off_mgrEnemies) {
        void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
        if (cMgr) off_mgrEnemies = FieldOffset(cMgr, "enemies");
    }
    if (!off_mgrEnemies) return false;

    void* enemyMgr = *(void**)((char*)mgr + off_mgrEnemies);
    if (!enemyMgr || !IsUnityObjectAlive(enemyMgr)) {
        Log("SpawnEnemy: enemyMgr is null");
        return false;
    }

    if (!mi_GetEnemyPrefab) {
        void* cEM = FindClass("Assembly-CSharp", "", "EnemyManager");
        if (cEM) {
            mi_GetEnemyPrefab = FindMethod(cEM, "GetPrefab", 1);
            if (mi_GetEnemyPrefab) fn_GetEnemyPrefab = (t_GetEnemyPrefab)MethodPtr(mi_GetEnemyPrefab);
        }
    }
    if (!mi_GetEnemyPrefab) {
        Log("SpawnEnemy: mi_GetEnemyPrefab not found");
        return false;
    }

    int eTypeArg = enemyType;
    void* eArgs[1] = { &eTypeArg };
    void* eExc = nullptr;
    void* enemyComp = il2cpp_runtime_invoke(mi_GetEnemyPrefab, enemyMgr, eArgs, &eExc);
    if (eExc || !enemyComp || !IsUnityObjectAlive(enemyComp)) {
        Log("SpawnEnemy: GetPrefab(%d) unavailable in current biome/mode", enemyType);
        return false;
    }

    void* prefabGO = fn_get_gameObject(enemyComp, mi_get_gameObject);
    if (!prefabGO || !IsUnityObjectAlive(prefabGO)) return false;

    Vector3 playerPos{ 0.0f, 1.0f, 1.0f };
    float facing = 1.0f;
    void* player = GetCurrentPlayer();
    if (player && fn_get_transform && fn_get_position) {
        void* tr = fn_get_transform(player, mi_get_transform);
        if (tr) {
            playerPos = fn_get_position(tr, mi_get_position);
            void* cTr = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
            void* mi_GetScale = cTr ? FindMethod(cTr, "get_localScale", 0) : nullptr;
            if (mi_GetScale) {
                void* exc = nullptr;
                void* res = il2cpp_runtime_invoke(mi_GetScale, tr, nullptr, &exc);
                if (!exc && res) {
                    Vector3 s = *(Vector3*)il2cpp_object_unbox(res);
                    if (s.x < 0.0f) facing = -1.0f;
                }
            }
        }
    }

    Vector3 spawnBase = playerPos;
    spawnBase.x += facing * 6.0f; // Spawn in front of monarch (facing direction)

    if (amount < 1) amount = 1;
    if (amount > 50) amount = 50;

    int spawnedCount = 0;
    for (int i = 0; i < amount; i++) {
        Vector3 pos = spawnBase;
        pos.x += ((rand() % 400) - 200) / 100.0f;
        Quaternion rot{ 0, 0, 0, 1 };
        void* spawned = fn_SpawnGO(prefabGO, pos, rot, nullptr, true, true, false, mi_SpawnGO);
        if (!spawned) spawned = fn_SpawnGO(prefabGO, pos, rot, nullptr, false, false, true, mi_SpawnGO);
        if (spawned) spawnedCount++;
    }

    if (spawnedCount > 0) {
        LogAction("SpawnEnemy", LogType::Success, "Spawned %d enemy/enemies (type %d) at x=%.1f", spawnedCount, enemyType, spawnBase.x);
    } else {
        LogAction("SpawnEnemy", LogType::Error, "Failed: SpawnGO returned null for enemy type %d", enemyType);
    }
    return spawnedCount > 0;
}

static int EnemyNameToType(const char* name) {
    if (!name) return 0;
    if (strstr(name, "TrollWeak") || strstr(name, "Greedling")) return 0;
    if (strstr(name, "TrollMedium")) return 1;
    if (strstr(name, "ToughTroll")) return 2;
    if (strstr(name, "Ogre")) return 3;
    if (strstr(name, "Squid") || strstr(name, "Flyer")) return 4;
    if (strstr(name, "Boss") || strstr(name, "Breeder")) return 5;
    if (strstr(name, "KillerBoss")) return 6;
    if (strstr(name, "Stealer")) return 7;
    if (strstr(name, "Crusher")) return 10;
    if (strstr(name, "Knight")) return 11;
    if (strstr(name, "Archer")) return 12;
    if (strstr(name, "Lurker")) return 14;
    return 0;
}

bool SpawnEnemyType(int enemyType, int amount) {
    QueueAction([enemyType, amount]() {
        DoSpawnEnemy(enemyType, amount);
    });
    return true;
}

bool SpawnEnemy(const char* enemyName, int amount) {
    int type = EnemyNameToType(enemyName);
    return SpawnEnemyType(type, amount);
}

static void* ResolveTruePrefabFromInstance(void* go) {
    if (!go || !IsUnityObjectAlive(go)) return nullptr;
    static void* cPool = nullptr;
    static void* mi_GetPool = nullptr;
    static size_t offPoolPrefab = 0;
    static bool s_poolInited = false;
    if (!s_poolInited) {
        cPool = FindClass("Assembly-CSharp", "", "Pool");
        if (cPool) {
            mi_GetPool = FindMethod(cPool, "GetPoolFromPrefabInstance", 1);
            offPoolPrefab = FieldOffset(cPool, "prefab");
            if (!offPoolPrefab) offPoolPrefab = FieldOffset(cPool, "_prefab");
        }
        s_poolInited = true;
    }
    if (mi_GetPool && offPoolPrefab) {
        typedef void* (*t_GetPool)(void*, const void*);
        void* pool = ((t_GetPool)MethodPtr(mi_GetPool))(go, mi_GetPool);
        if (pool && IsUnityObjectAlive(pool)) {
            void* truePrefab = *(void**)((char*)pool + offPoolPrefab);
            if (truePrefab && IsUnityObjectAlive(truePrefab)) return truePrefab;
        }
    }
    return go;
}

static void* FindAnimalPrefab(const char* animalType) {
    if (!animalType) return nullptr;

    // 1. Specialized lookups from official level / holder controllers
    if (_stricmp(animalType, "Deer") == 0) {
        void* cIntro = FindClass("Assembly-CSharp", "", "IntroSequence");
        if (cIntro && fn_FindAll) {
            void* typeIntro = il2cpp_type_get_object(il2cpp_class_get_type(cIntro));
            if (typeIntro) {
                void* arr = fn_FindAll(typeIntro, mi_FindAll);
                if (arr && il2cpp_array_length(arr) > 0) {
                    void* intro = *(void**)((char*)arr + 0x20);
                    size_t offDeer = FieldOffset(cIntro, "deerPrefab");
                    if (offDeer && intro && IsUnityObjectAlive(intro)) {
                        void* dComp = *(void**)((char*)intro + offDeer);
                        if (dComp && fn_get_gameObject) {
                            void* dGo = fn_get_gameObject(dComp, mi_get_gameObject);
                            if (dGo && IsUnityObjectAlive(dGo)) return ResolveTruePrefabFromInstance(dGo);
                        }
                    }
                }
            }
        }
        void* holder = GetHolderInstance();
        if (holder && fn_GetCharByTag) {
            void* deerStr = il2cpp_string_new("Deer");
            void* character = deerStr ? fn_GetCharByTag(holder, deerStr, mi_GetCharByTag) : nullptr;
            if (character && IsUnityObjectAlive(character) && fn_get_gameObject) {
                void* go = fn_get_gameObject(character, mi_get_gameObject);
                if (go && IsUnityObjectAlive(go)) return ResolveTruePrefabFromInstance(go);
            }
        }
    } else if (_stricmp(animalType, "Rabbit") == 0 || _stricmp(animalType, "Critter") == 0) {
        void* cPop = FindClass("Assembly-CSharp", "", "PopulationController");
        if (cPop && fn_FindAll) {
            void* typePop = il2cpp_type_get_object(il2cpp_class_get_type(cPop));
            if (typePop) {
                void* arr = fn_FindAll(typePop, mi_FindAll);
                if (arr) {
                    unsigned count = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    void* mi_GetPrefab = FindMethod(cPop, "GetPrefabToSpawn", 0);
                    typedef void* (*t_GetPrefab)(void*, const void*);
                    t_GetPrefab fn_GetPrefab = mi_GetPrefab ? (t_GetPrefab)MethodPtr(mi_GetPrefab) : nullptr;
                    size_t offPrefab = FieldOffset(cPop, "prefab");

                    for (unsigned i = 0; i < count; i++) {
                        if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                        if (fn_GetPrefab) {
                            void* go = fn_GetPrefab(items[i], mi_GetPrefab);
                            if (go && IsUnityObjectAlive(go)) return ResolveTruePrefabFromInstance(go);
                        }
                        if (offPrefab) {
                            void* go = *(void**)((char*)items[i] + offPrefab);
                            if (go && IsUnityObjectAlive(go)) return ResolveTruePrefabFromInstance(go);
                        }
                    }
                }
            }
        }
    } else if (_stricmp(animalType, "Boar") == 0 || _stricmp(animalType, "Piglet") == 0 || _stricmp(animalType, "BoarPiglet") == 0) {
        bool isPiglet = (_stricmp(animalType, "Piglet") == 0 || _stricmp(animalType, "BoarPiglet") == 0);
        void* cBSG = FindClass("Assembly-CSharp", "", "BoarSpawnGroup");
        if (cBSG && fn_FindAll) {
            void* typeBSG = il2cpp_type_get_object(il2cpp_class_get_type(cBSG));
            if (typeBSG) {
                void* arr = fn_FindAll(typeBSG, mi_FindAll);
                if (arr) {
                    unsigned count = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    size_t offField = isPiglet ? FieldOffset(cBSG, "boarPigletPrefab") : FieldOffset(cBSG, "boarPrefab");
                    for (unsigned i = 0; i < count; i++) {
                        if (items[i] && IsUnityObjectAlive(items[i]) && offField) {
                            void* go = *(void**)((char*)items[i] + offField);
                            if (go && IsUnityObjectAlive(go)) return ResolveTruePrefabFromInstance(go);
                        }
                    }
                }
            }
        }
    }

    // 2. Component search with Pool prefab resolution
    const char* compName = nullptr;
    if (_stricmp(animalType, "Deer") == 0) compName = "Deer";
    else if (_stricmp(animalType, "Rabbit") == 0 || _stricmp(animalType, "Critter") == 0) compName = "Critter";
    else if (_stricmp(animalType, "Boar") == 0) compName = "Boar";
    else if (_stricmp(animalType, "Piglet") == 0 || _stricmp(animalType, "BoarPiglet") == 0) compName = "BoarPiglet";

    if (compName && fn_FindAll) {
        void* cComp = FindClass("Assembly-CSharp", "", compName);
        if (cComp) {
            void* typeObj = il2cpp_type_get_object(il2cpp_class_get_type(cComp));
            if (typeObj) {
                void* arr = fn_FindAll(typeObj, mi_FindAll);
                if (arr) {
                    unsigned count = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < count; i++) {
                        if (items[i] && fn_get_gameObject) {
                            void* go = fn_get_gameObject(items[i], mi_get_gameObject);
                            if (go && IsUnityObjectAlive(go)) return ResolveTruePrefabFromInstance(go);
                        }
                    }
                }
            }
        }
    }

    // 3. Fallback to FindPrefabFallback with exact and substring searches
    if (_stricmp(animalType, "Deer") == 0) {
        void* go = FindPrefabFallback("Deer");
        if (go) return go;
    } else if (_stricmp(animalType, "Rabbit") == 0 || _stricmp(animalType, "Critter") == 0) {
        void* go = FindPrefabFallback("Critter");
        if (!go) go = FindPrefabFallback("Rabbit");
        if (!go) go = FindPrefabFallback("Bunny");
        if (go) return go;
    } else if (_stricmp(animalType, "Boar") == 0) {
        void* go = FindPrefabFallback("Boar");
        if (go) return go;
    } else if (_stricmp(animalType, "Piglet") == 0 || _stricmp(animalType, "BoarPiglet") == 0) {
        void* go = FindPrefabFallback("BoarPiglet");
        if (!go) go = FindPrefabFallback("Piglet");
        if (go) return go;
    }

    return nullptr;
}

static bool DoSpawnAnimal(const char* animalType, int amount) {
    EnsureAttached();
    if (!EnsureSpawnerInited() || !fn_FindAll) {
        Log("SpawnAnimal: spawner components not ready");
        return false;
    }

    void* prefabGO = FindAnimalPrefab(animalType);
    if (!prefabGO || !IsUnityObjectAlive(prefabGO)) {
        LogAction("SpawnAnimal", LogType::Error, "Failed: Prefab for animal '%s' not found", animalType ? animalType : "null");
        return false;
    }

    void* arr = fn_FindAll(g_typeManagers, mi_FindAll);
    void* parent = nullptr;
    if (arr) {
        unsigned count = il2cpp_array_length(arr);
        void** items = (void**)((char*)arr + 0x20);
        for (unsigned i = 0; i < count; i++) {
            if (!items[i]) continue;
            void* g = fn_get_gameObject(items[i], mi_get_gameObject);
            if (g && fn_ActiveInHier(g, mi_ActiveInHier)) {
                if (off_mgrWorld) {
                    void* world = *(void**)((char*)items[i] + off_mgrWorld);
                    if (world && IsUnityObjectAlive(world) && off_worldGameLayer) {
                        void* gl = *(void**)((char*)world + off_worldGameLayer);
                        if (gl && IsUnityObjectAlive(gl)) parent = gl;
                    }
                }
                break;
            }
        }
    }

    Vector3 playerPos{ 0.0f, 1.0f, 1.0f };
    void* player = GetCurrentPlayer();
    if (player && fn_get_transform && fn_get_position) {
        void* tr = fn_get_transform(player, mi_get_transform);
        if (tr) {
            playerPos = fn_get_position(tr, mi_get_position);
        }
    }

    if (amount < 1) amount = 1;
    if (amount > 50) amount = 50;

    void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    void* mi_SetActive = cGO ? FindMethod(cGO, "SetActive", 1) : nullptr;
    typedef void (*t_SetActive)(void*, bool, const void*);
    t_SetActive fn_SetActive = mi_SetActive ? (t_SetActive)MethodPtr(mi_SetActive) : nullptr;

    int spawnedCount = 0;
    for (int i = 0; i < amount; i++) {
        Vector3 spawnPos = playerPos;
        spawnPos.x += ((rand() % 400) - 200) / 100.0f;
        spawnPos.y = playerPos.y;
        spawnPos.z = playerPos.z;

        Quaternion rot{ 0, 0, 0, 1 };
        void* spawned = fn_SpawnGO(prefabGO, spawnPos, rot, parent, true, true, false, mi_SpawnGO);
        if (!spawned) {
            spawned = fn_SpawnGO(prefabGO, spawnPos, rot, parent, false, false, true, mi_SpawnGO);
        }
        if (spawned && IsUnityObjectAlive(spawned)) {
            if (fn_SetActive) fn_SetActive(spawned, true, mi_SetActive);
            spawnedCount++;
        }
    }

    if (spawnedCount > 0) {
        LogAction("SpawnAnimal", LogType::Success, "Spawned %d '%s'(s) near monarch (x=%.1f)",
            spawnedCount, animalType, playerPos.x);
    } else {
        LogAction("SpawnAnimal", LogType::Error, "Failed to spawn '%s' (SpawnGO returned null)", animalType);
    }
    return spawnedCount > 0;
}

bool SpawnAnimal(const char* animalType, int amount) {
    std::string sType = animalType ? animalType : "";
    QueueAction([sType, amount]() {
        DoSpawnAnimal(sType.c_str(), amount);
    });
    return true;
}

static void* LoadResourceGO(const char* path) {
    if (!path || !il2cpp_string_new) return nullptr;
    void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
    if (!cRes) return nullptr;
    void* mi_Load = FindMethod(cRes, "Load", 1);
    if (!mi_Load) return nullptr;
    void* sPath = il2cpp_string_new(path);
    void* args[1] = { sPath };
    void* exc = nullptr;
    return il2cpp_runtime_invoke(mi_Load, nullptr, args, &exc);
}

static void* FindSteedPrefab(const char* mountName) {
    if (!mountName) return nullptr;

    int targetType = NormalizeSteedType(MountNameToSteedType(mountName));

    // 1. Try SteedX.GetPrefabPath(SteedType) directly from Assembly-CSharp if available
    if (targetType >= 0) {
        static void* s_cSteedX = nullptr;
        static void* s_mi_GetPrefabPath = nullptr;
        static bool s_steedXInited = false;
        if (!s_steedXInited) {
            s_cSteedX = FindClass("Assembly-CSharp", "", "SteedX");
            if (s_cSteedX) {
                s_mi_GetPrefabPath = FindMethod(s_cSteedX, "GetPrefabPath", 1);
            }
            s_steedXInited = true;
        }
        if (s_mi_GetPrefabPath && MethodPtr(s_mi_GetPrefabPath)) {
            typedef void* (*t_GetPrefabPath)(int, const void*);
            void* ilStr = ((t_GetPrefabPath)MethodPtr(s_mi_GetPrefabPath))(targetType, s_mi_GetPrefabPath);
            if (ilStr) {
                void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
                void* mi_Load = cRes ? FindMethod(cRes, "Load", 1) : nullptr;
                if (mi_Load) {
                    void* args[1] = { ilStr };
                    void* exc = nullptr;
                    void* go = il2cpp_runtime_invoke(mi_Load, nullptr, args, &exc);
                    if (go) return go;
                }
            }
        }
    }

    // 2. Exact path table matching SteedX.GetPrefabPath(SteedType)
    const char* path = nullptr;
    switch (targetType) {
        case 0:  path = "Prefabs/Steeds/Bear"; break;
        case 1:  path = "Prefabs/Steeds/Griffin P1"; break;
        case 2:  path = "Prefabs/Steeds/Lizard"; break;
        case 3:  path = "Prefabs/Steeds/Reindeer"; break;
        case 4:  path = "Prefabs/Steeds/Spookyhorse"; break;
        case 5:  path = "Prefabs/Steeds/Stag"; break;
        case 6:  path = "Prefabs/Steeds/Unicorn"; break;
        case 7:  path = "Prefabs/Steeds/Warhorse P1"; break;
        case 8:  path = "Prefabs/Steeds/Horse Regular"; break;
        case 10: path = "Prefabs/Steeds/Horse Stamina"; break;
        case 11: path = "Prefabs/Steeds/Horse Burst"; break;
        case 12: path = "Prefabs/Steeds/Horse Fast"; break;
        case 13: path = "Prefabs/Steeds/Wolf P1"; break;
        case 14: path = "Prefabs/Steeds/Beetle"; break;
        case 15: path = "Prefabs/Steeds/Golem"; break;
        case 16: path = "Prefabs/Steeds/Gamigin"; break;
        case 21: path = "Prefabs/Steeds/Gullinbursti"; break;
        case 22: path = "Prefabs/Steeds/Sleipnir"; break;
        case 24: path = "Prefabs/Steeds/Catcart_norselands"; break;
        case 25: path = "Prefabs/Steeds/Kelpie"; break;
        case 26: path = "Prefabs/Steeds/Horse DayNight_norselands"; break;
        case 29: path = "Prefabs/Steeds/Greece/Hippocampus Greece"; break;
        case 30: path = "Prefabs/Steeds/Greece/Cerberus Greece"; break;
        case 31: path = "Prefabs/Steeds/Greece/Spider Greece"; break;
        case 32: path = "Prefabs/Steeds/Greece/Chariot Day Greece"; break;
        case 34: path = "Prefabs/Steeds/Greece/Pegasus Greece"; break;
        case 35: path = "Prefabs/Steeds/Greece/Donkey Greece"; break;
        case 36: path = "Prefabs/Steeds/Greece/Molossian Hound Greece"; break;
        case 37: path = "Prefabs/Steeds/Greece/Chimera Greece"; break;
        case 38: path = "Prefabs/Steeds/Rainbow Pony"; break;
        case 39: path = "Prefabs/Steeds/Egypt/Camel Egypt"; break;
        case 40: path = "Prefabs/Steeds/Egypt/Crocodile"; break;
        case 41: path = "Prefabs/Steeds/Egypt/LargeBlackCat Egypt"; break;
        case 42: path = "Prefabs/Steeds/Egypt/Scarab_Egypt"; break;
        case 43: path = "Prefabs/Steeds/Egypt/Scorpion_Egypt"; break;
        case 44: path = "Prefabs/Steeds/Egypt/Chariot Egypt"; break;
        case 45: path = "Prefabs/Steeds/Egypt/Skeleton Horse Stamina Egypt"; break;
        default: break;
    }

    if (path) {
        void* go = LoadResourceGO(path);
        if (go) return go;
    }

    // 3. Safe fallback: only search loaded Steed components matching targetType (NEVER generic GameObjects!)
    if (targetType >= 0) {
        void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
        void* cRes = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
        void* miResFind = cRes ? FindMethod(cRes, "FindObjectsOfTypeAll", 1) : nullptr;
        if (cSteed && miResFind && MethodPtr(miResFind)) {
            t_FindObjectsOfTypeAll fnResFind = (t_FindObjectsOfTypeAll)MethodPtr(miResFind);
            void* arr = fnResFind(il2cpp_type_get_object(il2cpp_class_get_type(cSteed)), miResFind);
            if (arr) {
                unsigned n = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                void* mi_get_steedType = FindMethod(cSteed, "get_steedType", 0);
                size_t off_steedType = FieldOffset(cSteed, "steedType");
                if (!off_steedType) off_steedType = FieldOffset(cSteed, "_steedType");
                for (unsigned i = 0; i < n; i++) {
                    if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                    void* go = fn_get_gameObject ? fn_get_gameObject(items[i], mi_get_gameObject) : nullptr;
                    if (!go) continue;
                    int st = InferSteedTypeFromObject(items[i], go, mi_get_steedType, off_steedType, nullptr, nullptr);
                    if (st == targetType) {
                        return go;
                    }
                }
            }
        }
    }

    return nullptr;
}

static bool DoSpawnMount(const char* mountName) {
    EnsureAttached();
    if (!EnsureSpawnerInited() || !fn_FindAll) {
        Log("SpawnMount: spawner components not ready");
        return false;
    }

    // 1. Clean up any existing duplicates in the scene and check if this mount already exists
    DeduplicateAndScanMounts();
    int targetType = NormalizeSteedType(MountNameToSteedType(mountName));
    if (targetType >= 0 && IsMountAlreadySpawned(mountName)) {
        LogAction("SpawnMount", LogType::Info, "Mount '%s' already exists on this island (prevented duplicate spawn)", mountName);
        return false;
    }

    void* prefabGO = FindSteedPrefab(mountName);
    if (!prefabGO || !IsUnityObjectAlive(prefabGO)) {
        LogAction("SpawnMount", LogType::Error, "Failed: Prefab for mount '%s' not found", mountName ? mountName : "null");
        return false;
    }

    void* arr = fn_FindAll(g_typeManagers, mi_FindAll);
    void* parent = nullptr;
    if (arr) {
        unsigned count = il2cpp_array_length(arr);
        void** items = (void**)((char*)arr + 0x20);
        for (unsigned i = 0; i < count; i++) {
            if (!items[i]) continue;
            void* g = fn_get_gameObject(items[i], mi_get_gameObject);
            if (g && fn_ActiveInHier(g, mi_ActiveInHier)) {
                if (off_mgrWorld) {
                    void* world = *(void**)((char*)items[i] + off_mgrWorld);
                    if (world && IsUnityObjectAlive(world) && off_worldGameLayer) {
                        void* gl = *(void**)((char*)world + off_worldGameLayer);
                        if (gl && IsUnityObjectAlive(gl)) parent = gl;
                    }
                }
                break;
            }
        }
    }

    Vector3 playerPos{ 0.0f, 1.0f, 1.0f };
    void* player = GetCurrentPlayer();
    if (player && fn_get_transform && fn_get_position) {
        void* tr = fn_get_transform(player, mi_get_transform);
        if (tr) {
            playerPos = fn_get_position(tr, mi_get_position);
        }
    }

    Vector3 spawnPos = playerPos;
    spawnPos.x += 2.5f;

    Quaternion rot{ 0, 0, 0, 1 };
    void* spawned = nullptr;

    // 2. Instantiate directly via UnityEngine.Object.Instantiate(prefab, pos, rot, parent)
    // just like native SteedSpawn.SpawnSteed / Kingdom.RecvFreeSteed, bypassing Pool.SpawnGO's
    // BiomeData.GetAssetSwap(prefab) which otherwise swaps mounts into a different biome steed!
    static void* s_mi_Instantiate4 = nullptr;
    static void* s_mi_Instantiate3 = nullptr;
    static bool s_instInited = false;
    if (!s_instInited) {
        void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
        if (cObj && il2cpp_class_get_methods) {
            void* iter = nullptr;
            void* m = nullptr;
            while ((m = il2cpp_class_get_methods(cObj, &iter)) != nullptr) {
                if (strcmp(il2cpp_method_get_name(m), "Instantiate") != 0) continue;
                if (il2cpp_method_is_generic(m)) continue;
                unsigned pCount = il2cpp_method_get_param_count(m);
                if (pCount == 4 && !s_mi_Instantiate4) {
                    s_mi_Instantiate4 = m;
                } else if (pCount == 3 && !s_mi_Instantiate3) {
                    // Check if 2nd param is Vector3
                    if (il2cpp_method_get_param && il2cpp_type_get_name) {
                        void* pt = il2cpp_method_get_param(m, 1);
                        char* tn = pt ? il2cpp_type_get_name(pt) : nullptr;
                        if (tn && strstr(tn, "Vector3")) s_mi_Instantiate3 = m;
                    }
                }
            }
        }
        s_instInited = true;
    }

    if (s_mi_Instantiate4 && MethodPtr(s_mi_Instantiate4) && parent) {
        typedef void* (*t_Inst4)(void*, Vector3, Quaternion, void*, const void*);
        spawned = ((t_Inst4)MethodPtr(s_mi_Instantiate4))(prefabGO, spawnPos, rot, parent, s_mi_Instantiate4);
    }
    if (!spawned && s_mi_Instantiate3 && MethodPtr(s_mi_Instantiate3)) {
        typedef void* (*t_Inst3)(void*, Vector3, Quaternion, const void*);
        spawned = ((t_Inst3)MethodPtr(s_mi_Instantiate3))(prefabGO, spawnPos, rot, s_mi_Instantiate3);
    }
    if (!spawned) {
        spawned = fn_SpawnGO(prefabGO, spawnPos, rot, parent, false, false, true, mi_SpawnGO);
        if (!spawned) {
            spawned = fn_SpawnGO(prefabGO, spawnPos, rot, parent, true, true, false, mi_SpawnGO);
        }
    }

    if (spawned && IsUnityObjectAlive(spawned)) {
        void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
        void* mi_SetActive = cGO ? FindMethod(cGO, "SetActive", 1) : nullptr;
        if (mi_SetActive && MethodPtr(mi_SetActive)) {
            typedef void (*t_SetActive)(void*, bool, const void*);
            ((t_SetActive)MethodPtr(mi_SetActive))(spawned, true, mi_SetActive);
        }

        void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
        if (cSteed && fn_GetComponent) {
            void* steedComp = fn_GetComponent(spawned, il2cpp_type_get_object(il2cpp_class_get_type(cSteed)), mi_GetComponent);
            if (steedComp) {
                // Native initialization matching SteedSpawn.SpawnSteed / Kingdom.RecvFreeSteed
                static void* s_mi_OnBirth = nullptr;
                static void* s_mi_SetMode = nullptr;
                static void* s_mi_ClearRiderVisual = nullptr;
                static size_t s_off_steedType = 0;
                static size_t s_off_disable = 0;
                static size_t s_off_block = 0;
                static bool s_steedInitResolved = false;
                if (!s_steedInitResolved) {
                    s_mi_OnBirth = FindMethod(cSteed, "OnBirth", 1);
                    s_mi_SetMode = FindMethod(cSteed, "SetMode", 2);
                    s_mi_ClearRiderVisual = FindMethod(cSteed, "ClearRiderVisual", 0);
                    s_off_steedType = FieldOffset(cSteed, "steedType");
                    if (!s_off_steedType) s_off_steedType = FieldOffset(cSteed, "_steedType");
                    s_off_disable = FieldOffset(cSteed, "disableSteedSwitching");
                    s_off_block   = FieldOffset(cSteed, "blockClientPayment");
                    s_steedInitResolved = true;
                }

                if (targetType >= 0 && s_off_steedType) {
                    *(int*)((char*)steedComp + s_off_steedType) = targetType;
                }
                if (s_mi_OnBirth && MethodPtr(s_mi_OnBirth)) {
                    typedef void (*t_OnBirth)(void*, float, const void*);
                    ((t_OnBirth)MethodPtr(s_mi_OnBirth))(steedComp, 0.0f, s_mi_OnBirth);
                }
                if (s_mi_SetMode && MethodPtr(s_mi_SetMode)) {
                    typedef void (*t_SetMode)(void*, int, void*, const void*);
                    ((t_SetMode)MethodPtr(s_mi_SetMode))(steedComp, 0 /*SteedMode.Free*/, nullptr, s_mi_SetMode);
                }
                if (s_mi_ClearRiderVisual && MethodPtr(s_mi_ClearRiderVisual)) {
                    typedef void (*t_ClearRider)(void*, const void*);
                    ((t_ClearRider)MethodPtr(s_mi_ClearRiderVisual))(steedComp, s_mi_ClearRiderVisual);
                }
                if (s_off_disable) *(bool*)((char*)steedComp + s_off_disable) = false;
                if (s_off_block)   *(bool*)((char*)steedComp + s_off_block) = false;
            }
        }

        if (targetType >= 0) {
            AcquireSRWLockExclusive(&s_availLock);
            s_existingSteedTypes.insert(targetType);
            ReleaseSRWLockExclusive(&s_availLock);
        }

        extern void InvalidateMapPois();
        InvalidateMapPois();
        LogAction("SpawnMount", LogType::Success, "Spawned mount '%s' near monarch (x=%.1f)", mountName, spawnPos.x);
        return true;
    }

    LogAction("SpawnMount", LogType::Error, "Failed to spawn mount '%s'", mountName);
    return false;
}

bool SpawnMount(const char* mountName) {
    std::string sName = mountName ? mountName : "";
    QueueAction([sName]() {
        DoSpawnMount(sName.c_str());
    });
    return true;
}

void ClearCoins() {
    QueueAction([]() {
        EnsureAttached();
        void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
        typedef void (*t_Destroy)(void* obj, const void* mi);
        static t_Destroy fn_Destroy = nullptr;
        static void* mi_Destroy = nullptr;
        if (!fn_Destroy && cObj) {
            mi_Destroy = FindMethod(cObj, "Destroy", 1);
            fn_Destroy = (t_Destroy)MethodPtr(mi_Destroy);
        }
        if (!fn_Destroy) {
            LogAction("ClearCoins", LogType::Error, "Failed: UnityEngine.Object.Destroy method not found");
            return;
        }

        void* cCurr = FindClass("Assembly-CSharp", "", "DroppableCurrency");
        if (!cCurr || !fn_FindAll) {
            LogAction("ClearCoins", LogType::Error, "Failed: DroppableCurrency class or FindAll not found");
            return;
        }
        void* arr = fn_FindAll(il2cpp_type_get_object(il2cpp_class_get_type(cCurr)), mi_FindAll);
        if (!arr) {
            LogAction("ClearCoins", LogType::Info, "No droppable currency found on ground");
            return;
        }
        unsigned count = il2cpp_array_length(arr);
        void** items = (void**)((char*)arr + 0x20);

        int cleared = 0;
        for (unsigned i = 0; i < count; i++) {
            if (!items[i]) continue;
            void* go = fn_get_gameObject(items[i], mi_get_gameObject);
            if (go && fn_ActiveInHier(go, mi_ActiveInHier)) {
                fn_Destroy(go, mi_Destroy);
                cleared++;
            }
        }
        LogAction("ClearCoins", LogType::Success, "Cleared %d dropped currency objects from ground", cleared);
    });
}

void SpawnPeasantHotkey() {
    SpawnUnit("Peasant", 1, true);
}
