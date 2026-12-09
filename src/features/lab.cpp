#include "lab.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>
#include <utility>
#include "il2cpp.h"
#include "config.h"
#include "cheats.h"
#include "monitor_reader.h"

static void* g_typeDay = nullptr;
static void* g_typeWall = nullptr;
static void* g_typeTree = nullptr;

static bool EnsureLabInited() {
    static bool inited = false;
    if (inited) return true;

    void* cDay = FindClass("Assembly-CSharp", "", "Day");
    if (cDay) g_typeDay = il2cpp_type_get_object(il2cpp_class_get_type(cDay));

    void* cWall = FindClass("Assembly-CSharp", "", "Wall");
    if (cWall) g_typeWall = il2cpp_type_get_object(il2cpp_class_get_type(cWall));

    void* cTree = FindClass("Assembly-CSharp", "", "Tree");
    if (cTree) g_typeTree = il2cpp_type_get_object(il2cpp_class_get_type(cTree));

    inited = (g_typeDay != nullptr);
    return inited;
}

static void* GetDayInstance() {
    if (!EnsureLabInited() || !fn_FindAll || !g_typeDay) return nullptr;
    void* arr = fn_FindAll(g_typeDay, mi_FindAll);
    if (!arr) return nullptr;
    unsigned n = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    for (unsigned i = 0; i < n; i++) {
        if (items[i]) return items[i];
    }
    return nullptr;
}

// Helper to correctly set BlenderFloat struct (8 bytes: int enabled, float value)
static void SetBlenderFloat(void* base, size_t offset, bool enabled, float val) {
    if (!base || !offset) return;
    char* ptr = (char*)base + offset;
    *(int*)ptr = enabled ? 1 : 0;
    *(float*)(ptr + 4) = val;
}

// Helper to correctly set BlenderColor struct (20 bytes: int enabled, float r, g, b, a)
static void SetBlenderColor(void* base, size_t offset, bool enabled, float r, float g, float b, float a) {
    if (!base || !offset) return;
    char* ptr = (char*)base + offset;
    *(int*)ptr = enabled ? 1 : 0;
    float* col = (float*)(ptr + 4);
    col[0] = r;
    col[1] = g;
    col[2] = b;
    col[3] = a;
}

static int s_activeWeatherOverride = 0; // 0=Natural, 1=Clear, 2=Rain, 3=Thunderstorm, 4=Fog

static void* GetManagersInstance() {
    EnsureAttached();
    static void* cMgr = nullptr;
    static void* mi_Inst = nullptr;
    static bool s_mgrInited = false;
    if (!s_mgrInited) {
        cMgr = FindClass("Assembly-CSharp", "", "Managers");
        if (cMgr) mi_Inst = FindMethod(cMgr, "get_Inst", 0);
        s_mgrInited = true;
    }
    if (mi_Inst) {
        typedef void* (*t_GetInst)(const void*);
        void* inst = ((t_GetInst)MethodPtr(mi_Inst))(mi_Inst);
        if (inst) return inst;
        return il2cpp_runtime_invoke(mi_Inst, nullptr, nullptr, nullptr);
    }
    return nullptr;
}

static void* GetDirectorInstance() {
    EnsureLabInited();
    void* mgr = GetManagersInstance();
    if (mgr) {
        static void* cMgr = nullptr;
        static size_t off_dir = 0;
        static void* mi_dir = nullptr;
        static bool s_dirInited = false;
        if (!s_dirInited) {
            cMgr = FindClass("Assembly-CSharp", "", "Managers");
            if (cMgr) {
                off_dir = FieldOffset(cMgr, "director");
                if (!off_dir) off_dir = FieldOffset(cMgr, "_director");
                if (!off_dir) off_dir = FieldOffset(cMgr, "<director>k__BackingField");
                mi_dir = FindMethod(cMgr, "get_director", 0);
            }
            s_dirInited = true;
        }
        if (off_dir) {
            void* dir = *(void**)((char*)mgr + off_dir);
            if (dir) return dir;
        }
        if (mi_dir) {
            typedef void* (*t_GetDir)(void*, const void*);
            void* dir = ((t_GetDir)MethodPtr(mi_dir))(mgr, mi_dir);
            if (dir) return dir;
        }
    }
    static void* tDir = nullptr;
    if (!tDir) {
        void* cDir = FindClass("Assembly-CSharp", "", "Director");
        if (cDir) tDir = il2cpp_type_get_object(il2cpp_class_get_type(cDir));
    }
    if (tDir && fn_FindAll) {
        void* arr = fn_FindAll(tDir, mi_FindAll);
        if (arr && il2cpp_array_length(arr) > 0) {
            return *(void**)((char*)arr + 0x20);
        }
    }
    return nullptr;
}

static void* GetWorldInstance() {
    EnsureAttached();
    void* inst = GetManagersInstance();
    if (inst) {
        static void* cMgr = nullptr;
        static void* mi_get_world = nullptr;
        static size_t off_world = 0;
        static bool s_worldInited = false;
        if (!s_worldInited) {
            cMgr = FindClass("Assembly-CSharp", "", "Managers");
            if (cMgr) {
                mi_get_world = FindMethod(cMgr, "get_world", 0);
                off_world = FieldOffset(cMgr, "world");
                if (!off_world) off_world = FieldOffset(cMgr, "_world");
            }
            s_worldInited = true;
        }
        if (mi_get_world) {
            typedef void* (*t_GetWorld)(void*, const void*);
            void* w = ((t_GetWorld)MethodPtr(mi_get_world))(inst, mi_get_world);
            if (w) return w;
        }
        if (off_world) {
            void* w = *(void**)((char*)inst + off_world);
            if (w) return w;
        }
    }
    static void* tWorld = nullptr;
    if (!tWorld) {
        void* cWorld = FindClass("Assembly-CSharp", "", "World");
        if (cWorld) tWorld = il2cpp_type_get_object(il2cpp_class_get_type(cWorld));
    }
    if (tWorld && fn_FindAll) {
        void* arr = fn_FindAll(tWorld, mi_FindAll);
        if (arr && il2cpp_array_length(arr) > 0) {
            return *(void**)((char*)arr + 0x20);
        }
    }
    return nullptr;
}

static void DoSetSeason(int season) {
    EnsureAttached();
    void* director = GetDirectorInstance();
    if (!director) {
        LogAction("SetSeason", LogType::Error, "Failed: Director instance not found");
        return;
    }
    void* cDir = FindClass("Assembly-CSharp", "", "Director");
    if (!cDir) {
        LogAction("SetSeason", LogType::Error, "Failed: Director class not found");
        return;
    }

    // Season enum: Summer = 1, Autumn = 2, Winter = 4, Spring = 8
    // User passes: 0=Spring, 1=Summer, 2=Autumn, 3=Winter
    // In Kingdom Two Crowns, a 64-day yearly cycle is ordered:
    // Spring (days 1..16), Summer (days 17..32), Autumn (days 33..48), Winter (days 49..64).
    const int seasonValues[] = { 8, 1, 2, 4 };
    const char* sNames[] = { "Spring", "Summer", "Autumn", "Winter" };
    int targetEnum = (season >= 0 && season < 4) ? seasonValues[season] : 1;
    const char* sName = (season >= 0 && season < 4) ? sNames[season] : "Unknown";

    int baseSeasonStartDay = (targetEnum == 8) ? 1 : (targetEnum == 1) ? 17 : (targetEnum == 2) ? 33 : 49;
    void* mi_GetSeasonStartDay = FindMethod(cDir, "GetSeasonStartDay", 1);
    if (mi_GetSeasonStartDay) {
        void* gArgs[1] = { &targetEnum };
        void* exc = nullptr;
        void* res = il2cpp_runtime_invoke(mi_GetSeasonStartDay, director, gArgs, &exc);
        if (!exc && res) {
            int qDay = *(int*)il2cpp_object_unbox(res);
            // Normalize into 1..64 base cycle offset in case GetSeasonStartDay already added _currentYear * 64
            if (qDay > 0) baseSeasonStartDay = ((qDay - 1) % 64) + 1;
        }
    }

    size_t off_islandDays = FieldOffset(cDir, "_islandDays");
    size_t off_startDay = FieldOffset(cDir, "<CurrentSeasonStartDay>k__BackingField");
    size_t off_curSeason = FieldOffset(cDir, "_currentSeason");
    size_t off_overrideWinter = FieldOffset(cDir, "overrideBlenderStatesToWinter");

    int currentIslandDays = off_islandDays ? *(int*)((char*)director + off_islandDays) : 1;
    if (currentIslandDays < 1) currentIslandDays = 1;
    int cycleYear = (currentIslandDays - 1) / 64;
    int targetSeasonStartDay = (cycleYear * 64) + baseSeasonStartDay;

    // 1. Invoke Director.set_CurrentSeason natively so all seasonal events, transitions, and callbacks trigger cleanly
    // NOTE: Do NOT modify _islandDays, _networkDaysInReign, CampaignSaveData.totalGameDays, or ReignInfo.daysSurvived
    // so changing the season never alters or doubles the player's actual Reign Day / Island Day counter!
    void* mi_set_CurrentSeason = FindMethod(cDir, "set_CurrentSeason", 1);
    if (mi_set_CurrentSeason) {
        // If current season already equals targetEnum, briefly set _curSeason to 0 so the setter's equality check passes
        if (off_curSeason && *(int*)((char*)director + off_curSeason) == targetEnum) {
            *(int*)((char*)director + off_curSeason) = 0;
        }
        void* sArgs[1] = { &targetEnum };
        il2cpp_runtime_invoke(mi_set_CurrentSeason, director, sArgs, nullptr);
    } else if (off_curSeason) {
        *(int*)((char*)director + off_curSeason) = targetEnum;
    }
    void* mi_OnStartSeason = FindMethod(cDir, "OnStartSeason", 1);
    if (mi_OnStartSeason) {
        void* sArgs[1] = { &targetEnum };
        il2cpp_runtime_invoke(mi_OnStartSeason, director, sArgs, nullptr);
    }
    if (off_curSeason) {
        *(int*)((char*)director + off_curSeason) = targetEnum;
    }
    if (off_startDay) {
        *(int*)((char*)director + off_startDay) = targetSeasonStartDay;
    }
    if (off_overrideWinter) {
        *(bool*)((char*)director + off_overrideWinter) = (targetEnum == 4);
    }

    // 2. Update Director.lastSeasonTransitionPercentages (float[9] indexed by Season enum)
    size_t off_transArr = FieldOffset(cDir, "lastSeasonTransitionPercentages");
    if (off_transArr) {
        void* arr = *(void**)((char*)director + off_transArr);
        if (arr) {
            unsigned len = il2cpp_array_length(arr);
            float* data = (float*)((char*)arr + 0x20);
            for (unsigned i = 0; i < len; i++) {
                data[i] = 0.0f;
            }
            if ((unsigned)targetEnum < len) {
                data[targetEnum] = 1.0f;
            }
        }
    }

    // 3. Update previous season
    void* mi_UpdatePreviousSeason = FindMethod(cDir, "UpdatePreviousSeason", 0);
    if (mi_UpdatePreviousSeason) {
        il2cpp_runtime_invoke(mi_UpdatePreviousSeason, director, nullptr, nullptr);
    }

    // 5. Direct World instance synchronization
    void* world = GetWorldInstance();
    void* cWorld = FindClass("Assembly-CSharp", "", "World");
    if (world && cWorld) {
        size_t off_wSeason = FieldOffset(cWorld, "currentSeason");
        if (off_wSeason) {
            *(int*)((char*)world + off_wSeason) = targetEnum;
        }

        // Set _forceUpdateFoliage so World.Update() safely refreshes all foliage colors natively
        size_t off_forceFoliage = FieldOffset(cWorld, "_forceUpdateFoliage");
        if (off_forceFoliage) {
            *(bool*)((char*)world + off_forceFoliage) = true;
        }

        // Call World.UpdateSeasonValues() - updates World.seasonTransitionPercentages safely
        void* mi_UpdateSeasonValues = FindMethod(cWorld, "UpdateSeasonValues", 0);
        if (mi_UpdateSeasonValues) {
            il2cpp_runtime_invoke(mi_UpdateSeasonValues, world, nullptr, nullptr);
        }

        // Directly invoke World.ForceUpdateAllFoliage() to update colors and leaf states immediately
        void* mi_ForceUpdateAllFoliage = FindMethod(cWorld, "ForceUpdateAllFoliage", 0);
        if (mi_ForceUpdateAllFoliage) {
            il2cpp_runtime_invoke(mi_ForceUpdateAllFoliage, world, nullptr, nullptr);
        }
    }

    // 6. Blender weather/seasonal state override (Safe local state blend only - NO network write)
    void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
    void* cBlender = FindClass("Assembly-CSharp", "", "Blender");
    if (cMgr && cBlender && fn_FindAll) {
        void* tMgr = il2cpp_type_get_object(il2cpp_class_get_type(cMgr));
        void* arrMgr = fn_FindAll(tMgr, mi_FindAll);
        if (arrMgr && il2cpp_array_length(arrMgr) > 0) {
            void* mgr = *(void**)((char*)arrMgr + 0x20);
            if (mgr) {
                size_t off_blender = FieldOffset(cMgr, "blender");
                void* blender = off_blender ? *(void**)((char*)mgr + off_blender) : nullptr;
                if (blender) {
                    size_t off_stateP1 = FieldOffset(cBlender, "stateP1");
                    void* stateP1 = off_stateP1 ? *(void**)((char*)blender + off_stateP1) : nullptr;
                    void* cBlenderState = FindClass("Assembly-CSharp", "", "BlenderState");
                    if (stateP1 && cBlenderState) {
                        size_t off_snow = FieldOffset(cBlenderState, "snow");
                        if (off_snow) {
                            SetBlenderFloat(stateP1, off_snow, targetEnum == 4, (targetEnum == 4) ? 1.0f : 0.0f);
                        }
                    }

                    void* mi_BlendAll = FindMethod(cBlender, "BlendAllStates", 0);
                    if (mi_BlendAll) il2cpp_runtime_invoke(mi_BlendAll, blender, nullptr, nullptr);
                }
            }
        }
    }

    // 6a. Force immediate visual refresh on all building, wall, and foliage variants
    void* cVariant = FindClass("Assembly-CSharp", "", "SeasonVariantController");
    if (cVariant && fn_FindAll) {
        void* tVariant = il2cpp_type_get_object(il2cpp_class_get_type(cVariant));
        if (tVariant) {
            void* arrV = fn_FindAll(tVariant, mi_FindAll);
            if (arrV) {
                unsigned vCount = il2cpp_array_length(arrV);
                void** vItems = (void**)((char*)arrV + 0x20);
                void* mi_UV0 = FindMethod(cVariant, "UpdateVariant", 0);
                void* mi_UV1 = FindMethod(cVariant, "UpdateVariant", 1);
                for (unsigned i = 0; i < vCount; i++) {
                    if (!vItems[i] || !IsUnityObjectAlive(vItems[i])) continue;
                    if (mi_UV0) {
                        il2cpp_runtime_invoke(mi_UV0, vItems[i], nullptr, nullptr);
                    } else if (mi_UV1) {
                        void* uArgs[1] = { &targetEnum };
                        il2cpp_runtime_invoke(mi_UV1, vItems[i], uArgs, nullptr);
                    }
                }
            }
        }
    }

    // 6b. Synchronize ground snow faders and animated snow accumulation
    void* cSnow = FindClass("Assembly-CSharp", "", "SnowController");
    if (cSnow && fn_FindAll) {
        void* tSnow = il2cpp_type_get_object(il2cpp_class_get_type(cSnow));
        if (tSnow) {
            void* arrSnow = fn_FindAll(tSnow, mi_FindAll);
            if (arrSnow) {
                unsigned sCount = il2cpp_array_length(arrSnow);
                void** sItems = (void**)((char*)arrSnow + 0x20);
                void* mi_SetWinterTrans = FindMethod(cSnow, "SetWinterTransition", 1);
                void* mi_MeltAll = FindMethod(cSnow, "MeltAllSnow", 0);
                void* mi_FadeOut = FindMethod(cSnow, "FadeOutGroundSnow", 0);
                void* mi_FadeIn = FindMethod(cSnow, "FadeInGroundSnow", 0);
                void* mi_StartFadeIn = FindMethod(cSnow, "StartGroundSnowFadeIn", 0);
                void* mi_AnimFadeIn = FindMethod(cSnow, "StartAnimatedFadeIn", 0);
                void* mi_AnimFadeOut = FindMethod(cSnow, "StartAnimatedFadeOut", 0);

                bool isWinter = (targetEnum == 4);
                float transVal = isWinter ? 1.0f : 0.0f;
                void* transArgs[1] = { &transVal };

                for (unsigned i = 0; i < sCount; i++) {
                    if (!sItems[i] || !IsUnityObjectAlive(sItems[i])) continue;
                    if (mi_SetWinterTrans) {
                        il2cpp_runtime_invoke(mi_SetWinterTrans, sItems[i], transArgs, nullptr);
                    }
                    if (isWinter) {
                        if (mi_FadeIn) il2cpp_runtime_invoke(mi_FadeIn, sItems[i], nullptr, nullptr);
                        else if (mi_StartFadeIn) il2cpp_runtime_invoke(mi_StartFadeIn, sItems[i], nullptr, nullptr);
                        if (mi_AnimFadeIn) il2cpp_runtime_invoke(mi_AnimFadeIn, sItems[i], nullptr, nullptr);
                    } else {
                        if (mi_MeltAll) il2cpp_runtime_invoke(mi_MeltAll, sItems[i], nullptr, nullptr);
                        else if (mi_FadeOut) il2cpp_runtime_invoke(mi_FadeOut, sItems[i], nullptr, nullptr);
                        if (mi_AnimFadeOut) il2cpp_runtime_invoke(mi_AnimFadeOut, sItems[i], nullptr, nullptr);
                    }
                }
            }
        }
    }

    // 7. Apply global shader properties in Unity
    void* cShader = FindClass("UnityEngine.CoreModule", "UnityEngine", "Shader");
    if (cShader) {
        void* mi_SetGlobalFloat = FindMethod(cShader, "SetGlobalFloat", 2);
        if (mi_SetGlobalFloat && il2cpp_string_new) {
            float vSummer = (targetEnum == 1) ? 1.0f : 0.0f;
            float vAutumn = (targetEnum == 2) ? 1.0f : 0.0f;
            float vWinter = (targetEnum == 4) ? 1.0f : 0.0f;
            float vSpring = (targetEnum == 8) ? 1.0f : 0.0f;
            auto SetShader = [&](const char* prop, float val) {
                void* str = il2cpp_string_new(prop);
                void* args[2] = { str, &val };
                void* exc = nullptr;
                il2cpp_runtime_invoke(mi_SetGlobalFloat, nullptr, args, &exc);
            };
            SetShader("_SeasonSummer", vSummer);
            SetShader("_SeasonAutumn", vAutumn);
            SetShader("_SeasonWinter", vWinter);
            SetShader("_SeasonSpring", vSpring);
        }
    }

    LogAction("SetSeason", LogType::Success, "Season switched to %s (Day %d, Enum %d)", sName, currentIslandDays, targetEnum);
}


void SetSeason(int season) {
    static DWORD s_lastSeasonTick = 0;
    DWORD now = GetTickCount();
    if (now - s_lastSeasonTick < 500) return; // Prevent crash from rapid clicking
    s_lastSeasonTick = now;
    QueueAction([season]() { DoSetSeason(season); });
}

// Direct physical weather cleanup via Unity ParticleSystem & CloudController
static void ClearWeatherParticles(bool stopAllRainSnow) {
    void* cPS = FindClass("UnityEngine.ParticleSystemModule", "UnityEngine", "ParticleSystem");
    if (!cPS || !fn_FindAll) return;

    static void* s_tPS = nullptr;
    static void* s_miClear = nullptr; static bool s_clearHasArg = false;
    static void* s_miStop  = nullptr; static bool s_stopHasArg  = false;
    static void* s_miPlay  = nullptr; static bool s_playHasArg  = false;
    static void* s_miGetName = nullptr;
    static bool  s_psReflInited = false;
    if (!s_psReflInited) {
        s_tPS = il2cpp_type_get_object(il2cpp_class_get_type(cPS));
        s_miClear = FindMethod(cPS, "Clear", 0);
        if (!s_miClear) { s_miClear = FindMethod(cPS, "Clear", 1); s_clearHasArg = (s_miClear != nullptr); }
        s_miStop = FindMethod(cPS, "Stop", 0);
        if (!s_miStop)  { s_miStop  = FindMethod(cPS, "Stop", 1);  s_stopHasArg  = (s_miStop != nullptr); }
        s_miPlay = FindMethod(cPS, "Play", 0);
        if (!s_miPlay)  { s_miPlay  = FindMethod(cPS, "Play", 1);  s_playHasArg  = (s_miPlay != nullptr); }
        void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
        s_miGetName = cGO ? FindMethod(cGO, "get_name", 0) : nullptr;
        s_psReflInited = true;
    }
    if (!s_tPS) return;

    auto InvokePS = [](void* mi, bool hasArg, void* ps) {
        if (!mi || !ps) return;
        void* exc = nullptr;
        if (hasArg) {
            bool withChildren = true;
            void* args[1] = { &withChildren };
            il2cpp_runtime_invoke(mi, ps, args, &exc);
        } else {
            il2cpp_runtime_invoke(mi, ps, nullptr, &exc);
        }
    };

    void* arr = fn_FindAll(s_tPS, mi_FindAll);
    if (!arr) return;

    unsigned count = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    typedef void* (*t_GetNameFn)(void*, const void*);
    t_GetNameFn fnGetName = s_miGetName ? (t_GetNameFn)MethodPtr(s_miGetName) : nullptr;

    for (unsigned i = 0; i < count; i++) {
        if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
        void* go = fn_get_gameObject ? fn_get_gameObject(items[i], mi_get_gameObject) : nullptr;
        if (!go || !IsUnityObjectAlive(go)) continue;

        void* strName = fnGetName ? fnGetName(go, s_miGetName) : nullptr;
        if (IsValidUserPointer(strName)) {
            const wchar_t* wstr = (const wchar_t*)((char*)strName + 0x14);
            int slen = *(int*)((char*)strName + 0x10);
            if (slen > 0 && slen < 128) {
                wchar_t wbuf[128];
                memcpy(wbuf, wstr, slen * sizeof(wchar_t));
                wbuf[slen] = L'\0';

                bool isPrecip = (wcsstr(wbuf, L"Rain") != nullptr ||
                                 wcsstr(wbuf, L"rain") != nullptr ||
                                 wcsstr(wbuf, L"Snow") != nullptr ||
                                 wcsstr(wbuf, L"snow") != nullptr ||
                                 wcsstr(wbuf, L"Sand") != nullptr ||
                                 wcsstr(wbuf, L"sand") != nullptr ||
                                 wcsstr(wbuf, L"Precip") != nullptr ||
                                 wcsstr(wbuf, L"Hail") != nullptr ||
                                 wcsstr(wbuf, L"Drop") != nullptr);

                if (isPrecip) {
                    if (stopAllRainSnow) {
                        InvokePS(s_miStop, s_stopHasArg, items[i]);
                        InvokePS(s_miClear, s_clearHasArg, items[i]);
                    } else {
                        InvokePS(s_miPlay, s_playHasArg, items[i]);
                    }
                }
            }
        }
    }

    // Also suppress/restore Pharaoh Lands SandstormController haze & particle systems
    static void*  s_tSand = nullptr;
    static void*  s_miSetEnabled = nullptr;
    static void*  s_miStopCoro = nullptr;
    static void*  s_miSetColor = nullptr;
    static size_t s_offSandPS = 0;
    static size_t s_offSandMat = 0;
    static bool   s_sandInited = false;
    if (!s_sandInited) {
        void* cSand = FindClass("Assembly-CSharp", "", "SandstormController");
        if (cSand) {
            s_tSand = il2cpp_type_get_object(il2cpp_class_get_type(cSand));
            s_offSandPS = FieldOffset(cSand, "sandStormParticleSystem");
            s_offSandMat = FieldOffset(cSand, "materialToChange");
        }
        void* cBeh = FindClass("UnityEngine.CoreModule", "UnityEngine", "Behaviour");
        void* cMono = FindClass("UnityEngine.CoreModule", "UnityEngine", "MonoBehaviour");
        void* cMat = FindClass("UnityEngine.CoreModule", "UnityEngine", "Material");
        s_miSetEnabled = cBeh ? FindMethod(cBeh, "set_enabled", 1) : nullptr;
        s_miStopCoro   = cMono ? FindMethod(cMono, "StopAllCoroutines", 0) : nullptr;
        s_miSetColor   = cMat ? FindMethod(cMat, "SetColor", 2) : nullptr;
        s_sandInited = true;
    }
    if (s_tSand && fn_FindAll) {
        void* sArr = fn_FindAll(s_tSand, mi_FindAll);
        if (sArr) {
            void* mi_SetEnabled = s_miSetEnabled;
            void* mi_StopCoro   = s_miStopCoro;
            void* mi_SetColor   = s_miSetColor;
            size_t off_sandPS   = s_offSandPS;
            size_t off_sandMat  = s_offSandMat;

            unsigned sn = il2cpp_array_length(sArr);
            void** sItems = (void**)((char*)sArr + 0x20);
            for (unsigned i = 0; i < sn; i++) {
                void* sc = sItems[i];
                if (!sc || !IsUnityObjectAlive(sc)) continue;
                if (stopAllRainSnow) {
                    if (mi_StopCoro) { void* exc = nullptr; il2cpp_runtime_invoke(mi_StopCoro, sc, nullptr, &exc); }
                    if (mi_SetEnabled) { bool bOff = false; void* a[1] = { &bOff }; void* exc = nullptr; il2cpp_runtime_invoke(mi_SetEnabled, sc, a, &exc); }
                    if (off_sandPS) {
                        void* ps = *(void**)((char*)sc + off_sandPS);
                        if (ps && IsUnityObjectAlive(ps)) {
                            InvokePS(s_miStop, s_stopHasArg, ps);
                            InvokePS(s_miClear, s_clearHasArg, ps);
                        }
                    }
                    if (off_sandMat && mi_SetColor) {
                        void* mat = *(void**)((char*)sc + off_sandMat);
                        if (mat && IsUnityObjectAlive(mat)) {
                            void* colorName = il2cpp_string_new("_Color");
                            if (colorName) {
                                struct Color4 { float r, g, b, a; } clearWhite{ 1.0f, 1.0f, 1.0f, 0.0f };
                                void* cArgs[2] = { colorName, &clearWhite };
                                void* exc = nullptr;
                                il2cpp_runtime_invoke(mi_SetColor, mat, cArgs, &exc);
                            }
                        }
                    }
                } else {
                    if (mi_SetEnabled) { bool bOn = true; void* a[1] = { &bOn }; void* exc = nullptr; il2cpp_runtime_invoke(mi_SetEnabled, sc, a, &exc); }
                }
            }
        }
    }
}

// Manage and silence ThunderstormController coroutines and destroy active lightning entities
static void ClearLightningEntities(bool stopAll) {
    void* cTC = FindClass("Assembly-CSharp", "", "ThunderstormController");
    void* cALS = FindClass("Assembly-CSharp", "", "AmbientLightningStrike");
    void* cLS = FindClass("Assembly-CSharp", "", "LightningStrike");
    void* cBeh = FindClass("UnityEngine.CoreModule", "UnityEngine", "Behaviour");
    void* cMono = FindClass("UnityEngine.CoreModule", "UnityEngine", "MonoBehaviour");
    void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");

    void* mi_SetEnabled = cBeh ? FindMethod(cBeh, "set_enabled", 1) : nullptr;
    void* mi_StopCoroutines = cMono ? FindMethod(cMono, "StopAllCoroutines", 0) : nullptr;
    void* mi_Destroy = cObj ? FindMethod(cObj, "Destroy", 1) : nullptr;

    // 1. Manage ThunderstormController components in scene
    if (cTC && fn_FindAll) {
        void* tTC = il2cpp_type_get_object(il2cpp_class_get_type(cTC));
        if (tTC) {
            void* arr = fn_FindAll(tTC, mi_FindAll);
            if (arr) {
                unsigned count = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < count; i++) {
                    if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                    if (stopAll) {
                        if (mi_StopCoroutines) il2cpp_runtime_invoke(mi_StopCoroutines, items[i], nullptr, nullptr);
                        if (mi_SetEnabled) {
                            bool bVal = false;
                            void* args[1] = { &bVal };
                            il2cpp_runtime_invoke(mi_SetEnabled, items[i], args, nullptr);
                        }
                    } else {
                        if (mi_SetEnabled) {
                            bool bVal = true;
                            void* args[1] = { &bVal };
                            il2cpp_runtime_invoke(mi_SetEnabled, items[i], args, nullptr);
                        }
                    }
                }
            }
        }
    }

    // Direct AmbientManager reference check
    void* mgr = GetManagersInstance();
    void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
    void* cAmbient = FindClass("Assembly-CSharp", "", "AmbientManager");
    if (mgr && cMgr && cAmbient) {
        size_t off_ambient = FieldOffset(cMgr, "ambient");
        void* amb = off_ambient ? *(void**)((char*)mgr + off_ambient) : nullptr;
        if (amb && IsUnityObjectAlive(amb)) {
            size_t off_tc = FieldOffset(cAmbient, "<thunderstormController>k__BackingField");
            if (!off_tc) off_tc = FieldOffset(cAmbient, "_thunderstormController_k__BackingField");
            void* tc = off_tc ? *(void**)((char*)amb + off_tc) : nullptr;
            if (tc && IsUnityObjectAlive(tc)) {
                if (stopAll) {
                    if (mi_StopCoroutines) il2cpp_runtime_invoke(mi_StopCoroutines, tc, nullptr, nullptr);
                    if (mi_SetEnabled) {
                        bool bVal = false;
                        void* args[1] = { &bVal };
                        il2cpp_runtime_invoke(mi_SetEnabled, tc, args, nullptr);
                    }
                } else {
                    if (mi_SetEnabled) {
                        bool bVal = true;
                        void* args[1] = { &bVal };
                        il2cpp_runtime_invoke(mi_SetEnabled, tc, args, nullptr);
                    }
                }
            }
        }
    }

    // 2. Destroy any active AmbientLightningStrike / LightningStrike GameObjects in the scene
    if (stopAll && fn_FindAll && mi_Destroy) {
        auto DestroyAllOfType = [&](void* klass) {
            if (!klass) return;
            void* typeObj = il2cpp_type_get_object(il2cpp_class_get_type(klass));
            if (!typeObj) return;
            void* arr = fn_FindAll(typeObj, mi_FindAll);
            if (!arr) return;
            unsigned count = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < count; i++) {
                if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
                void* go = fn_get_gameObject ? fn_get_gameObject(items[i], mi_get_gameObject) : nullptr;
                void* target = (go && IsUnityObjectAlive(go)) ? go : items[i];
                void* dArgs[1] = { target };
                il2cpp_runtime_invoke(mi_Destroy, nullptr, dArgs, nullptr);
            }
        };
        DestroyAllOfType(cALS);
        DestroyAllOfType(cLS);
    }
}

// Robust helper to apply global shader float properties with zero-allocation property ID caching
static void SetGlobalShaderFloat(const char* propName, float val) {
    if (!propName) return;
    void* cShader = FindClass("UnityEngine.CoreModule", "UnityEngine", "Shader");
    if (!cShader) return;

    static int s_idFogStrength = 0;
    static int s_idDensity = 0;
    static void* s_mi_SetGlobalFloatImpl = nullptr;
    static void* s_mi_SetGlobalFloat = nullptr;
    static bool s_shaderInited = false;

    if (!s_shaderInited) {
        s_mi_SetGlobalFloatImpl = FindMethod(cShader, "SetGlobalFloatImpl", 2);
        s_mi_SetGlobalFloat = FindMethod(cShader, "SetGlobalFloat", 2);
        s_shaderInited = true;
    }

    int propID = 0;
    if (strcmp(propName, "_FogStrength") == 0) {
        if (s_idFogStrength == 0 && il2cpp_string_new) {
            void* mi_PropToID = FindMethod(cShader, "PropertyToID", 1);
            if (mi_PropToID) {
                void* sName = il2cpp_string_new("_FogStrength");
                void* pArgs[1] = { sName };
                void* ret = il2cpp_runtime_invoke(mi_PropToID, nullptr, pArgs, nullptr);
                if (ret) s_idFogStrength = *(int*)((char*)ret + 0x10);
            }
        }
        propID = s_idFogStrength;
    } else if (strcmp(propName, "_Density") == 0) {
        if (s_idDensity == 0 && il2cpp_string_new) {
            void* mi_PropToID = FindMethod(cShader, "PropertyToID", 1);
            if (mi_PropToID) {
                void* sName = il2cpp_string_new("_Density");
                void* pArgs[1] = { sName };
                void* ret = il2cpp_runtime_invoke(mi_PropToID, nullptr, pArgs, nullptr);
                if (ret) s_idDensity = *(int*)((char*)ret + 0x10);
            }
        }
        propID = s_idDensity;
    }

    if (propID != 0) {
        if (s_mi_SetGlobalFloatImpl) {
            typedef void (*t_SetGlFloat)(int, float, const void*);
            ((t_SetGlFloat)MethodPtr(s_mi_SetGlobalFloatImpl))(propID, val, s_mi_SetGlobalFloatImpl);
            return;
        }
        if (s_mi_SetGlobalFloat) {
            void* iArgs[2] = { &propID, &val };
            il2cpp_runtime_invoke(s_mi_SetGlobalFloat, nullptr, iArgs, nullptr);
            return;
        }
    }
}

static void DoSetWeather(int weatherType) {
    EnsureAttached();
    void* director = GetDirectorInstance();
    void* cDir = FindClass("Assembly-CSharp", "", "Director");
    void* cWeatherData = FindClass("Assembly-CSharp", "", "WeatherData");

    // Automatically synchronize Clear Weather toggle:
    // If selecting Rain, Storm, or Fog, clearWeather continuous wipe MUST be disabled!
    s_activeWeatherOverride = weatherType;
    if (weatherType != 1) {
        g_config.clearWeather = false;
        SaveConfig();
    } else {
        g_config.clearWeather = true;
        SaveConfig();
    }

    // BlenderState.Weather bitflags: Clear = 1, Foggy = 4, Precipitation = 32, Thunderstorm = 512
    int blenderWeatherEnum = 1; // Clear
    const char* wName = "Clear";
    if (weatherType == 1) { blenderWeatherEnum = 1; wName = "Clear"; }
    else if (weatherType == 2) { blenderWeatherEnum = 32; wName = "Rain"; }
    else if (weatherType == 3) { blenderWeatherEnum = 544; wName = "Thunderstorm"; } // Precipitation (32) | Thunderstorm (512)
    else if (weatherType == 4) { blenderWeatherEnum = 4; wName = "Fog"; }

    // 1. Invoke Director.CatchupQueuedWeatherState with WeatherData
    if (director && cDir && cWeatherData && il2cpp_object_new) {
        void* mi_ctor = FindMethod(cWeatherData, ".ctor", 3);
        void* mi_Catchup = FindMethod(cDir, "CatchupQueuedWeatherState", 1);
        if (mi_ctor && mi_Catchup) {
            void* weatherObj = il2cpp_object_new(cWeatherData);
            if (weatherObj) {
                size_t off_startDay = FieldOffset(cDir, "_startDay");
                size_t off_curSeason = FieldOffset(cDir, "currentSeason");
                if (!off_curSeason) off_curSeason = FieldOffset(cDir, "_currentSeason");
                int curDay = off_startDay ? *(int*)((char*)director + off_startDay) : 1;
                int curSeason = off_curSeason ? *(int*)((char*)director + off_curSeason) : 0;

                void* cArgs[3] = { &curDay, &blenderWeatherEnum, &curSeason };
                void* exc = nullptr;
                il2cpp_runtime_invoke(mi_ctor, weatherObj, cArgs, &exc);
                if (!exc) {
                    void* kArgs[1] = { weatherObj };
                    il2cpp_runtime_invoke(mi_Catchup, director, kArgs, &exc);
                }
            }
        }
    }

    // 2. Direct Blender synchronization via Managers.Inst
    void* mgr = GetManagersInstance();
    void* cMgr = FindClass("Assembly-CSharp", "", "Managers");
    void* cBlender = FindClass("Assembly-CSharp", "", "Blender");
    void* cBlenderState = FindClass("Assembly-CSharp", "", "BlenderState");

    if (mgr && cMgr && cBlender) {
        size_t off_blender = FieldOffset(cMgr, "blender");
        if (!off_blender) off_blender = FieldOffset(cMgr, "_blender");
        void* blender = off_blender ? *(void**)((char*)mgr + off_blender) : nullptr;
        if (!blender && director) {
            size_t off_dirBlender = FieldOffset(cDir, "blender");
            if (!off_dirBlender) off_dirBlender = FieldOffset(cDir, "_blender");
            if (off_dirBlender) blender = *(void**)((char*)director + off_dirBlender);
        }

        if (blender) {
            // Load and blend game's authored BlenderState asset via GetBlenderWeatherState & AddState
            void* authoredState = nullptr;
            void* mi_GetState = FindMethod(cBlender, "GetBlenderWeatherState", 3);
            if (mi_GetState) {
                size_t off_curSeason = director ? FieldOffset(cDir, "currentSeason") : 0;
                if (!off_curSeason && director) off_curSeason = FieldOffset(cDir, "_currentSeason");
                int curSeason = (director && off_curSeason) ? *(int*)((char*)director + off_curSeason) : 0;
                int partOfDay = 1; // Day
                void* sArgs[3] = { &blenderWeatherEnum, &curSeason, &partOfDay };
                void* exc = nullptr;
                authoredState = il2cpp_runtime_invoke(mi_GetState, blender, sArgs, &exc);
            }

            // Fallback: If GetBlenderWeatherState returned null for Fog, search Blender library
            if (!authoredState && weatherType == 4) {
                void* mi_FindState = FindMethod(cBlender, "FindState", 1);
                if (mi_FindState) {
                    const char* fogNames[] = { "Fog", "Foggy", "fog", "AutumnFog", "WinterFog" };
                    for (const char* fn : fogNames) {
                        void* str = il2cpp_string_new(fn);
                        void* fArgs[1] = { str };
                        void* exc = nullptr;
                        authoredState = il2cpp_runtime_invoke(mi_FindState, blender, fArgs, &exc);
                        if (authoredState && !exc) break;
                    }
                }
            }

            // Fallback 2: Dynamically create and configure a custom BlenderState object for Fog
            static void* s_customFogState = nullptr;
            if (!authoredState && weatherType == 4 && cBlenderState && il2cpp_object_new) {
                if (!s_customFogState) {
                    s_customFogState = il2cpp_object_new(cBlenderState);
                }
                if (s_customFogState) {
                    size_t off_fog = FieldOffset(cBlenderState, "fogDensity");
                    size_t off_fogColor = FieldOffset(cBlenderState, "fogColor");
                    size_t off_mist = FieldOffset(cBlenderState, "mistDensity");
                    size_t off_mistColor = FieldOffset(cBlenderState, "mistColor");
                    size_t off_haze = FieldOffset(cBlenderState, "hazeColor");
                    size_t off_overlayColor = FieldOffset(cBlenderState, "overlayColor");
                    size_t off_overlayDensity = FieldOffset(cBlenderState, "overlayDensity");
                    SetBlenderFloat(s_customFogState, off_fog, true, 1.0f);
                    SetBlenderColor(s_customFogState, off_fogColor, true, 0.88f, 0.90f, 0.94f, 0.95f);
                    SetBlenderFloat(s_customFogState, off_mist, true, 0.90f);
                    SetBlenderColor(s_customFogState, off_mistColor, true, 0.82f, 0.85f, 0.90f, 0.90f);
                    if (off_haze) SetBlenderColor(s_customFogState, off_haze, true, 0.85f, 0.88f, 0.92f, 0.85f);
                    if (off_overlayColor) SetBlenderColor(s_customFogState, off_overlayColor, true, 0.85f, 0.88f, 0.92f, 0.80f);
                    if (off_overlayDensity) SetBlenderFloat(s_customFogState, off_overlayDensity, true, 0.85f);
                    authoredState = s_customFogState;
                }
            }

            void* mi_AddStateP1 = FindMethod(cBlender, "AddStateP1", 5);
            void* mi_AddStateP2 = FindMethod(cBlender, "AddStateP2", 5);
            if (authoredState && mi_AddStateP1) {
                float duration = 0.5f;
                float startWeight = 0.0f;
                float targetWeight = 1.0f;
                bool additive = false;
                void* addArgs[5] = { authoredState, &duration, &startWeight, &targetWeight, &additive };
                il2cpp_runtime_invoke(mi_AddStateP1, blender, addArgs, nullptr);
                if (mi_AddStateP2) il2cpp_runtime_invoke(mi_AddStateP2, blender, addArgs, nullptr);
            }

            size_t off_stateP1 = FieldOffset(cBlender, "stateP1");
            size_t off_stateP2 = FieldOffset(cBlender, "stateP2");
            void* stateP1 = off_stateP1 ? *(void**)((char*)blender + off_stateP1) : nullptr;
            void* stateP2 = off_stateP2 ? *(void**)((char*)blender + off_stateP2) : nullptr;
            if (cBlenderState) {
                size_t off_rain = FieldOffset(cBlenderState, "rain");
                size_t off_snow = FieldOffset(cBlenderState, "snow");
                size_t off_cloud = FieldOffset(cBlenderState, "cloudDensity");
                if (!off_cloud) off_cloud = FieldOffset(cBlenderState, "clouds");
                size_t off_fog = FieldOffset(cBlenderState, "fogDensity");
                size_t off_fogColor = FieldOffset(cBlenderState, "fogColor");
                size_t off_mist = FieldOffset(cBlenderState, "mistDensity");
                size_t off_mistColor = FieldOffset(cBlenderState, "mistColor");
                size_t off_haze = FieldOffset(cBlenderState, "hazeColor");
                size_t off_overlayColor = FieldOffset(cBlenderState, "overlayColor");
                size_t off_overlayDensity = FieldOffset(cBlenderState, "overlayDensity");
                size_t off_lightning = FieldOffset(cBlenderState, "lightningStrikeProbability");
                size_t off_lightningInterval = FieldOffset(cBlenderState, "lightningStrikeTickInterval");

                auto ApplyState = [&](void* st) {
                    if (!st) return;
                    if (weatherType == 1) { // Clear
                        SetBlenderFloat(st, off_rain, false, 0.0f);
                        SetBlenderFloat(st, off_snow, false, 0.0f);
                        SetBlenderFloat(st, off_cloud, false, 0.0f);
                        SetBlenderFloat(st, off_fog, false, 0.0f);
                        SetBlenderColor(st, off_fogColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        SetBlenderFloat(st, off_mist, false, 0.0f);
                        SetBlenderColor(st, off_mistColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_haze) SetBlenderColor(st, off_haze, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayColor) SetBlenderColor(st, off_overlayColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayDensity) SetBlenderFloat(st, off_overlayDensity, false, 0.0f);
                        SetBlenderFloat(st, off_lightning, false, 0.0f);
                        SetBlenderFloat(st, off_lightningInterval, false, 9999.0f);
                    } else if (weatherType == 2) { // Rain
                        SetBlenderFloat(st, off_rain, true, 1.0f);
                        SetBlenderFloat(st, off_snow, false, 0.0f);
                        SetBlenderFloat(st, off_cloud, true, 0.8f);
                        SetBlenderFloat(st, off_fog, false, 0.0f);
                        SetBlenderColor(st, off_fogColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        SetBlenderFloat(st, off_mist, false, 0.0f);
                        SetBlenderColor(st, off_mistColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_haze) SetBlenderColor(st, off_haze, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayColor) SetBlenderColor(st, off_overlayColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayDensity) SetBlenderFloat(st, off_overlayDensity, false, 0.0f);
                        SetBlenderFloat(st, off_lightning, false, 0.0f);
                        SetBlenderFloat(st, off_lightningInterval, false, 9999.0f);
                    } else if (weatherType == 3) { // Thunderstorm
                        SetBlenderFloat(st, off_rain, true, 1.0f);
                        SetBlenderFloat(st, off_snow, false, 0.0f);
                        SetBlenderFloat(st, off_cloud, true, 1.0f);
                        SetBlenderFloat(st, off_fog, false, 0.0f);
                        SetBlenderColor(st, off_fogColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        SetBlenderFloat(st, off_mist, false, 0.0f);
                        SetBlenderColor(st, off_mistColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_haze) SetBlenderColor(st, off_haze, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayColor) SetBlenderColor(st, off_overlayColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayDensity) SetBlenderFloat(st, off_overlayDensity, false, 0.0f);
                        SetBlenderFloat(st, off_lightning, true, 0.06f);
                        SetBlenderFloat(st, off_lightningInterval, true, 8.0f);
                    } else if (weatherType == 4) { // Fog
                        SetBlenderFloat(st, off_rain, false, 0.0f);
                        SetBlenderFloat(st, off_snow, false, 0.0f);
                        SetBlenderFloat(st, off_cloud, true, 0.6f);
                        SetBlenderFloat(st, off_fog, true, 1.0f);
                        SetBlenderColor(st, off_fogColor, true, 0.88f, 0.90f, 0.94f, 0.95f);
                        SetBlenderFloat(st, off_mist, true, 0.90f);
                        SetBlenderColor(st, off_mistColor, true, 0.82f, 0.85f, 0.90f, 0.90f);
                        if (off_haze) SetBlenderColor(st, off_haze, true, 0.85f, 0.88f, 0.92f, 0.85f);
                        if (off_overlayColor) SetBlenderColor(st, off_overlayColor, true, 0.85f, 0.88f, 0.92f, 0.80f);
                        if (off_overlayDensity) SetBlenderFloat(st, off_overlayDensity, true, 0.85f);
                        SetBlenderFloat(st, off_lightning, false, 0.0f);
                        SetBlenderFloat(st, off_lightningInterval, false, 9999.0f);
                    }
                };
                ApplyState(stateP1);
                ApplyState(stateP2);
            }

            void* mi_BlendAll = FindMethod(cBlender, "BlendAllStates", 0);
            if (mi_BlendAll) il2cpp_runtime_invoke(mi_BlendAll, blender, nullptr, nullptr);
        }
    }

    // 3. Physical particle controllers: Clear/Stop immediately with 0ms delay
    ClearWeatherParticles(weatherType == 1 || weatherType == 4);

    // 4. Clear/manage lightning entities
    ClearLightningEntities(weatherType != 3);

    // 5. Apply global shader properties for Fog: _FogStrength is the native engine shader uniform
    SetGlobalShaderFloat("_FogStrength", (weatherType == 4) ? 1.0f : 0.0f);
    SetGlobalShaderFloat("_Density", (weatherType == 4) ? 1.0f : 0.0f);

    // 6. Clear clouds if setting Clear
    if (weatherType == 1) {
        void* cCloud = FindClass("Assembly-CSharp", "", "CloudController");
        if (cCloud && fn_FindAll) {
            void* tCloud = il2cpp_type_get_object(il2cpp_class_get_type(cCloud));
            void* cArr = fn_FindAll(tCloud, mi_FindAll);
            if (cArr) {
                unsigned cn = il2cpp_array_length(cArr);
                void** cItems = (void**)((char*)cArr + 0x20);
                void* mi_ClearClouds = FindMethod(cCloud, "ClearClouds", 0);
                for (unsigned i = 0; i < cn; i++) {
                    if (cItems[i] && mi_ClearClouds) {
                        il2cpp_runtime_invoke(mi_ClearClouds, cItems[i], nullptr, nullptr);
                    }
                }
            }
        }
    }

    LogAction("SetWeather", LogType::Success, "Weather switched immediately to %s", wName);
}

void SetWeather(int weatherType) {
    QueueAction([weatherType]() { DoSetWeather(weatherType); });
}

void DoLabWeatherTick() {
    static bool s_wasClearWeather = false;
    bool justToggledClear = (g_config.clearWeather && !s_wasClearWeather);
    bool justToggledOff   = (!g_config.clearWeather && s_wasClearWeather);
    s_wasClearWeather = g_config.clearWeather;

    // Fast path: when Clear Weather is OFF and no manual Fog override (4) is active, do zero work
    if (!g_config.clearWeather && !justToggledOff && s_activeWeatherOverride != 4) {
        return;
    }

    static DWORD s_lastClearWeatherTick = 0;
    DWORD now = GetTickCount();
    if (!justToggledClear && !justToggledOff && now - s_lastClearWeatherTick < 500) return;
    s_lastClearWeatherTick = now;

    EnsureAttached();

    static void* cMgr = nullptr;
    static void* cBlender = nullptr;
    static void* cBlenderState = nullptr;
    static void* cDir = nullptr;
    static void* cCloud = nullptr;
    static void* tCloud = nullptr;
    static void* mi_ClearClouds = nullptr;
    static void* mi_BlendAll = nullptr;
    static size_t off_blender = 0;
    static size_t off_dirBlender = 0;
    static size_t off_stateP1 = 0;
    static size_t off_stateP2 = 0;
    static size_t off_rain = 0;
    static size_t off_snow = 0;
    static size_t off_cloud = 0;
    static size_t off_fog = 0;
    static size_t off_fogColor = 0;
    static size_t off_mist = 0;
    static size_t off_mistColor = 0;
    static size_t off_haze = 0;
    static size_t off_overlayColor = 0;
    static size_t off_overlayDensity = 0;
    static size_t off_lightning = 0;
    static size_t off_lightningInterval = 0;
    static bool s_weatherReflInited = false;

    if (!s_weatherReflInited) {
        cMgr = FindClass("Assembly-CSharp", "", "Managers");
        if (cMgr) {
            off_blender = FieldOffset(cMgr, "blender");
            if (!off_blender) off_blender = FieldOffset(cMgr, "_blender");
        }
        cDir = FindClass("Assembly-CSharp", "", "Director");
        if (cDir) {
            off_dirBlender = FieldOffset(cDir, "blender");
            if (!off_dirBlender) off_dirBlender = FieldOffset(cDir, "_blender");
        }
        cBlender = FindClass("Assembly-CSharp", "", "Blender");
        if (cBlender) {
            off_stateP1 = FieldOffset(cBlender, "stateP1");
            off_stateP2 = FieldOffset(cBlender, "stateP2");
            mi_BlendAll = FindMethod(cBlender, "BlendAllStates", 0);
        }
        cBlenderState = FindClass("Assembly-CSharp", "", "BlenderState");
        if (cBlenderState) {
            off_rain = FieldOffset(cBlenderState, "rain");
            off_snow = FieldOffset(cBlenderState, "snow");
            off_cloud = FieldOffset(cBlenderState, "cloudDensity");
            if (!off_cloud) off_cloud = FieldOffset(cBlenderState, "clouds");
            off_fog = FieldOffset(cBlenderState, "fogDensity");
            off_fogColor = FieldOffset(cBlenderState, "fogColor");
            off_mist = FieldOffset(cBlenderState, "mistDensity");
            off_mistColor = FieldOffset(cBlenderState, "mistColor");
            off_haze = FieldOffset(cBlenderState, "hazeColor");
            off_overlayColor = FieldOffset(cBlenderState, "overlayColor");
            off_overlayDensity = FieldOffset(cBlenderState, "overlayDensity");
            off_lightning = FieldOffset(cBlenderState, "lightningStrikeProbability");
            off_lightningInterval = FieldOffset(cBlenderState, "lightningStrikeTickInterval");
        }
        cCloud = FindClass("Assembly-CSharp", "", "CloudController");
        if (cCloud) {
            tCloud = il2cpp_type_get_object(il2cpp_class_get_type(cCloud));
            mi_ClearClouds = FindMethod(cCloud, "ClearClouds", 0);
        }
        s_weatherReflInited = true;
    }

    static DWORD s_lastDeepCleanTick = 0;

    if (g_config.clearWeather) {
        // Deep scene silence on initial toggle or throttled to every 10s
        if (justToggledClear || (now - s_lastDeepCleanTick >= 10000)) {
            s_lastDeepCleanTick = now;
            ClearWeatherParticles(true);
            ClearLightningEntities(true);

            // Clear physical clouds
            if (tCloud && fn_FindAll && mi_ClearClouds) {
                void* cArr = fn_FindAll(tCloud, mi_FindAll);
                if (cArr) {
                    unsigned cn = il2cpp_array_length(cArr);
                    void** cItems = (void**)((char*)cArr + 0x20);
                    for (unsigned i = 0; i < cn; i++) {
                        if (cItems[i]) {
                            il2cpp_runtime_invoke(mi_ClearClouds, cItems[i], nullptr, nullptr);
                        }
                    }
                }
            }
        }

        // Ensure fog shaders remain off (using cached Property IDs)
        SetGlobalShaderFloat("_FogStrength", 0.0f);
        SetGlobalShaderFloat("_Density", 0.0f);

        void* mgr = GetManagersInstance();
        if (mgr && cMgr && cBlender) {
            void* blender = off_blender ? *(void**)((char*)mgr + off_blender) : nullptr;
            if (!blender) {
                void* director = GetDirectorInstance();
                if (director && off_dirBlender) {
                    blender = *(void**)((char*)director + off_dirBlender);
                }
            }

            if (blender) {
                void* stateP1 = off_stateP1 ? *(void**)((char*)blender + off_stateP1) : nullptr;
                void* stateP2 = off_stateP2 ? *(void**)((char*)blender + off_stateP2) : nullptr;
                if (cBlenderState) {
                    auto ClearState = [&](void* st) {
                        if (!st) return;
                        SetBlenderFloat(st, off_rain, false, 0.0f);
                        SetBlenderFloat(st, off_snow, false, 0.0f);
                        SetBlenderFloat(st, off_cloud, false, 0.0f);
                        SetBlenderFloat(st, off_fog, false, 0.0f);
                        SetBlenderColor(st, off_fogColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        SetBlenderFloat(st, off_mist, false, 0.0f);
                        SetBlenderColor(st, off_mistColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_haze) SetBlenderColor(st, off_haze, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayColor) SetBlenderColor(st, off_overlayColor, false, 0.0f, 0.0f, 0.0f, 0.0f);
                        if (off_overlayDensity) SetBlenderFloat(st, off_overlayDensity, false, 0.0f);
                        SetBlenderFloat(st, off_lightning, false, 0.0f);
                        SetBlenderFloat(st, off_lightningInterval, false, 9999.0f);
                    };
                    ClearState(stateP1);
                    ClearState(stateP2);
                }
                if (mi_BlendAll) il2cpp_runtime_invoke(mi_BlendAll, blender, nullptr, nullptr);
            }
        }
    } else if (s_activeWeatherOverride == 4) {
        // Maintain active manual Fog weather override
        void* mgr = GetManagersInstance();
        if (mgr && cMgr && cBlender) {
            void* blender = off_blender ? *(void**)((char*)mgr + off_blender) : nullptr;
            if (blender && cBlenderState) {
                void* stateP1 = off_stateP1 ? *(void**)((char*)blender + off_stateP1) : nullptr;
                void* stateP2 = off_stateP2 ? *(void**)((char*)blender + off_stateP2) : nullptr;
                auto MaintainFog = [&](void* st) {
                    if (!st) return;
                    SetGlobalShaderFloat("_FogStrength", 1.0f);
                    SetGlobalShaderFloat("_Density", 1.0f);
                    SetBlenderFloat(st, off_fog, true, 1.0f);
                    SetBlenderColor(st, off_fogColor, true, 0.88f, 0.90f, 0.94f, 0.95f);
                    SetBlenderFloat(st, off_mist, true, 0.90f);
                    SetBlenderColor(st, off_mistColor, true, 0.82f, 0.85f, 0.90f, 0.90f);
                    if (off_haze) SetBlenderColor(st, off_haze, true, 0.85f, 0.88f, 0.92f, 0.85f);
                    if (off_overlayColor) SetBlenderColor(st, off_overlayColor, true, 0.85f, 0.88f, 0.92f, 0.80f);
                    if (off_overlayDensity) SetBlenderFloat(st, off_overlayDensity, true, 0.85f);
                };
                MaintainFog(stateP1);
                MaintainFog(stateP2);
                if (mi_BlendAll) il2cpp_runtime_invoke(mi_BlendAll, blender, nullptr, nullptr);
            }
        }
    }
}

static void DoSkipTimePhase() {
    EnsureAttached();
    void* director = GetDirectorInstance();
    if (!director) {
        LogAction("SkipTimePhase", LogType::Error, "Failed: Director instance not found");
        return;
    }
    static void* cDir = nullptr;
    static size_t off_curTime = 0;
    static void* mi_AdvanceTo = nullptr;
    static void* mi_Advance = nullptr;
    static bool s_skipInited = false;
    if (!s_skipInited) {
        cDir = FindClass("Assembly-CSharp", "", "Director");
        if (cDir) {
            off_curTime = FieldOffset(cDir, "_currentTime");
            if (!off_curTime) off_curTime = FieldOffset(cDir, "currentTime");
            mi_AdvanceTo = FindMethod(cDir, "AdvanceTimeTo", 2);
            mi_Advance = FindMethod(cDir, "AdvanceTime", 1);
        }
        s_skipInited = true;
    }
    if (!cDir) {
        LogAction("SkipTimePhase", LogType::Error, "Failed: Director class not found");
        return;
    }

    float curTime = off_curTime ? *(float*)((char*)director + off_curTime) : 12.0f;

    // In Kingdom: Day is ~6.0f to 18.0f, Night is 18.0f to 6.0f
    bool isDay = (curTime >= 6.0f && curTime < 18.0f);
    float targetTime = isDay ? 18.5f : 6.0f;
    bool skipDays = !isDay; // If skipping night phase, jump to dawn of the next day

    if (mi_AdvanceTo) {
        void* args[2] = { &targetTime, &skipDays };
        void* exc = nullptr;
        il2cpp_runtime_invoke(mi_AdvanceTo, director, args, &exc);
        if (!exc) {
            LogAction("SkipTimePhase", LogType::Success, isDay ? "Skipped Day phase -> Night (18:30)" : "Skipped Night phase -> Dawn (6:00 AM next day)");
            return;
        }
    }

    // Fallback: AdvanceTime(6.0f)
    if (mi_Advance) {
        float hours = 6.0f;
        void* args[1] = { &hours };
        void* exc = nullptr;
        il2cpp_runtime_invoke(mi_Advance, director, args, &exc);
        if (!exc) {
            LogAction("SkipTimePhase", LogType::Success, "Advanced time by +6 hours");
            return;
        }
    }
    LogAction("SkipTimePhase", LogType::Error, "Failed: Director time advance execution error");
}

void DoLabDayTick() {
    if (!g_config.instantDaySkip) return;
    static DWORD s_lastDayCheck = 0;
    DWORD now = GetTickCount();
    if (now - s_lastDayCheck < 500) return;
    s_lastDayCheck = now;

    EnsureAttached();
    void* director = GetDirectorInstance();
    if (!director) return;

    static void* cDir = nullptr;
    static size_t off_curTime = 0;
    static void* mi_AdvanceTo = nullptr;
    static bool s_dayTickInited = false;
    if (!s_dayTickInited) {
        cDir = FindClass("Assembly-CSharp", "", "Director");
        if (cDir) {
            off_curTime = FieldOffset(cDir, "_currentTime");
            if (!off_curTime) off_curTime = FieldOffset(cDir, "currentTime");
            mi_AdvanceTo = FindMethod(cDir, "AdvanceTimeTo", 2);
        }
        s_dayTickInited = true;
    }
    if (!off_curTime) return;

    float curTime = *(float*)((char*)director + off_curTime);
    if (curTime >= 6.0f && curTime < 18.0f) {
        // Daytime detected: fast forward immediately to dusk (18:30)
        if (mi_AdvanceTo) {
            float duskTime = 18.5f;
            bool skipDays = false;
            void* args[2] = { &duskTime, &skipDays };
            il2cpp_runtime_invoke(mi_AdvanceTo, director, args, nullptr);
            LogAction("InstantDaySkip", LogType::Info, "Instant Day Skip: Fast-forwarded to dusk (18:30)");
        }
    }
}

void DoLabSeasonTick() {
    if (!g_config.lockSummer) return;
    static DWORD s_lastSeasonCheck = 0;
    DWORD now = GetTickCount();
    if (now - s_lastSeasonCheck < 2000) return;
    s_lastSeasonCheck = now;

    EnsureAttached();
    void* director = GetDirectorInstance();
    if (!director) return;

    static void* cDir = nullptr;
    static size_t off_curSeason = 0;
    static bool s_seasonTickInited = false;
    if (!s_seasonTickInited) {
        cDir = FindClass("Assembly-CSharp", "", "Director");
        if (cDir) off_curSeason = FieldOffset(cDir, "_currentSeason");
        s_seasonTickInited = true;
    }
    if (!cDir) return;

    int curSeason = off_curSeason ? *(int*)((char*)director + off_curSeason) : 1;

    if (curSeason != 1) {
        DoSetSeason(1);
    }
}

void SkipTimePhase() {
    static DWORD s_lastSkipTick = 0;
    DWORD now = GetTickCount();
    if (now - s_lastSkipTick < 500) return; // Prevent crash from rapid clicking
    s_lastSkipTick = now;
    QueueAction([]() { DoSkipTimePhase(); });
}

static void DoSetBloodMoon(bool disabled) {
    EnsureAttached();
    if (!disabled) return;

    bool changed = false;
    void* cCel = FindClass("Assembly-CSharp", "", "CelestialBody");
    if (cCel && fn_FindAll) {
        size_t off_celBm = FieldOffset(cCel, "isBloodMoon");
        if (off_celBm) {
            void* arr = fn_FindAll(il2cpp_type_get_object(il2cpp_class_get_type(cCel)), mi_FindAll);
            if (arr) {
                unsigned n = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < n; i++) {
                    if (items[i] && IsUnityObjectAlive(items[i])) {
                        *(bool*)((char*)items[i] + off_celBm) = false;
                        changed = true;
                    }
                }
            }
        }
    }

    void* day = GetDayInstance();
    void* cDay = day ? FindClass("Assembly-CSharp", "", "Day") : nullptr;
    size_t off_bm = cDay ? FieldOffset(cDay, "isBloodMoon") : 0;
    if (day && off_bm) {
        *(bool*)((char*)day + off_bm) = false;
        changed = true;
    }

    if (changed) {
        LogAction("BloodMoon", LogType::Success, "Blood moon forced OFF");
    }
}

void SetBloodMoon(bool disabled) {
    QueueAction([disabled]() { DoSetBloodMoon(disabled); });
}

static void DoApplyIndestructibleWalls() {
    EnsureAttached();
    if (!EnsureLabInited() || !fn_FindAll || !g_typeWall) {
        LogAction("IndestructibleWalls", LogType::Error, "Failed: Wall type or FindAll API not available");
        return;
    }
    void* arr = fn_FindAll(g_typeWall, mi_FindAll);
    if (!arr) {
        LogAction("IndestructibleWalls", LogType::Info, "No walls found in scene");
        return;
    }

    unsigned count = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    void* cDamageable = FindClass("Assembly-CSharp", "", "Damageable");
    if (!cDamageable) {
        LogAction("IndestructibleWalls", LogType::Error, "Failed: Damageable class not found");
        return;
    }

    size_t off_hp = FieldOffset(cDamageable, "_hitPoints");
    size_t off_maxHp = FieldOffset(cDamageable, "initialHitPoints");
    bool isIntHp = (off_hp != 0 && off_maxHp != 0);
    if (!isIntHp) {
        off_hp = FieldOffset(cDamageable, "currentHitpoints");
        off_maxHp = FieldOffset(cDamageable, "maxHitpoints");
    }

    int repaired = 0;
    for (unsigned i = 0; i < count; i++) {
        if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
        void* go = fn_get_gameObject(items[i], mi_get_gameObject);
        if (!go || !IsUnityObjectAlive(go)) continue;
        void* dmg = fn_GetComponent(go, il2cpp_type_get_object(il2cpp_class_get_type(cDamageable)), mi_GetComponent);
        if (dmg && IsUnityObjectAlive(dmg) && off_hp && off_maxHp) {
            if (isIntHp) {
                int maxH = *(int*)((char*)dmg + off_maxHp);
                *(int*)((char*)dmg + off_hp) = maxH;
            } else {
                float maxH = *(float*)((char*)dmg + off_maxHp);
                *(float*)((char*)dmg + off_hp) = maxH;
            }
            repaired++;
        }
    }
    LogAction("IndestructibleWalls", LogType::Success, "Max-repaired %d wall segments (scanned %u objects)", repaired, count);
}

void ApplyIndestructibleWalls() {
    QueueAction([]() { DoApplyIndestructibleWalls(); });
}

static DWORD s_lastCastleUpgradeTick = 0;

// Helper: Immediately finish any ongoing Castle construction, remove builder work orders,
// destroy scaffolding, and stop any looping _buildSoundPlaying AudioEmitter so hammering
// sounds never get orphaned when upgrading mid-construction or summon builders on Castle6/Castle7.
static void CompleteCastleBuildAndSilence(void* castleComp) {
    if (!castleComp || !IsUnityObjectAlive(castleComp) || !fn_get_gameObject || !fn_GetComponent) return;

    void* go = fn_get_gameObject(castleComp, mi_get_gameObject);
    if (!go || !IsUnityObjectAlive(go)) return;

    void* cCastle = FindClass("Assembly-CSharp", "", "Castle");
    void* cWB = FindClass("Assembly-CSharp", "", "WorkableBuilding");
    void* cCBC = FindClass("Assembly-CSharp", "", "ConstructionBuildingComponent");
    void* cAudioEmitter = FindClass("Assembly-CSharp", "", "AudioEmitter");
    if (!cAudioEmitter) cAudioEmitter = FindClass("Sonigon", "Sonigon", "AudioEmitter");

    void* mi_Stop0 = cAudioEmitter ? FindMethod(cAudioEmitter, "Stop", 0) : nullptr;
    void* mi_Stop1 = (!mi_Stop0 && cAudioEmitter) ? FindMethod(cAudioEmitter, "Stop", 1) : nullptr;

    auto StopAudioEmitter = [&](void* emitter) {
        if (!emitter) return;
        if (mi_Stop0) {
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_Stop0, emitter, nullptr, &exc);
        } else if (mi_Stop1) {
            bool allowFade = false;
            void* sArgs[1] = { &allowFade };
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_Stop1, emitter, sArgs, &exc);
        }
    };

    // 1. Resolve WorkableBuilding on Castle._keep or directly on Castle GameObject
    void* wb = nullptr;
    if (cCastle) {
        size_t off_keep = FieldOffset(cCastle, "_keep");
        if (off_keep) wb = *(void**)((char*)castleComp + off_keep);
    }
    if (!wb && cWB) {
        void* tWB = il2cpp_type_get_object(il2cpp_class_get_type(cWB));
        if (tWB) wb = fn_GetComponent(go, tWB, mi_GetComponent);
    }

    // 2. Resolve ConstructionBuildingComponent on WorkableBuilding._constructionBuilding / _constructionBuildingComponent or on Castle GameObject
    void* cbc = nullptr;
    if (wb && IsUnityObjectAlive(wb) && cWB) {
        size_t off_wbCbc = FieldOffset(cWB, "_constructionBuilding");
        if (!off_wbCbc) off_wbCbc = FieldOffset(cWB, "_constructionBuildingComponent");
        if (off_wbCbc) cbc = *(void**)((char*)wb + off_wbCbc);
    }
    if (!cbc && cCBC) {
        void* tCBC = il2cpp_type_get_object(il2cpp_class_get_type(cCBC));
        if (tCBC) cbc = fn_GetComponent(go, tCBC, mi_GetComponent);
    }

    size_t off_buildSoundPlaying = cCBC ? FieldOffset(cCBC, "_buildSoundPlaying") : 0;
    size_t off_buildPoints = cCBC ? FieldOffset(cCBC, "_buildPoints") : 0;
    size_t off_curBuildPoints = cCBC ? FieldOffset(cCBC, "_currentBuildPoints") : 0;
    size_t off_scaffolding = cCBC ? FieldOffset(cCBC, "_scaffolding") : 0;

    // 3. Stop any active _buildSoundPlaying before completing or destroying
    if (cbc && IsUnityObjectAlive(cbc) && off_buildSoundPlaying) {
        void* soundEmitter = *(void**)((char*)cbc + off_buildSoundPlaying);
        if (soundEmitter) {
            StopAudioEmitter(soundEmitter);
            *(void**)((char*)cbc + off_buildSoundPlaying) = nullptr;
        }
    }

    // 4. Complete construction on WorkableBuilding (removes work from Kingdom, stops builder hammering)
    if (wb && IsUnityObjectAlive(wb) && cWB) {
        void* mi_Complete = FindMethod(cWB, "CompleteConstruction", 0);
        if (mi_Complete) {
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_Complete, wb, nullptr, &exc);
        }
        void* mi_RemoveWork = FindMethod(cWB, "RemoveWork", 0);
        if (mi_RemoveWork) {
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_RemoveWork, wb, nullptr, &exc);
        }
    }

    // 5. ForceComplete on ConstructionBuildingComponent and set _currentBuildPoints = _buildPoints
    // so NeedsMoreWork is false even if Start()/InitializeBuild() hasn't run yet on a freshly spawned Castle!
    if (cbc && IsUnityObjectAlive(cbc) && cCBC) {
        if (off_buildPoints && off_curBuildPoints) {
            float totalPts = *(float*)((char*)cbc + off_buildPoints);
            if (totalPts > 0.0f) {
                *(float*)((char*)cbc + off_curBuildPoints) = totalPts;
            }
        }
        void* mi_ForceComplete = FindMethod(cCBC, "ForceComplete", 0);
        if (mi_ForceComplete) {
            void* exc = nullptr;
            il2cpp_runtime_invoke(mi_ForceComplete, cbc, nullptr, &exc);
        }
        if (off_scaffolding) {
            void* scaff = *(void**)((char*)cbc + off_scaffolding);
            if (scaff && IsUnityObjectAlive(scaff)) {
                void* scaffGo = fn_get_gameObject(scaff, mi_get_gameObject);
                void* cObj = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
                void* mi_Destroy = cObj ? FindMethod(cObj, "Destroy", 1) : nullptr;
                if (scaffGo && mi_Destroy) {
                    void* dArgs[1] = { scaffGo };
                    il2cpp_runtime_invoke(mi_Destroy, nullptr, dArgs, nullptr);
                }
            }
        }
        // Ensure _buildSoundPlaying is stopped after ForceComplete
        if (off_buildSoundPlaying) {
            void* soundEmitter = *(void**)((char*)cbc + off_buildSoundPlaying);
            if (soundEmitter) {
                StopAudioEmitter(soundEmitter);
                *(void**)((char*)cbc + off_buildSoundPlaying) = nullptr;
            }
        }
    }

    // Ensure the Castle GameObject itself is active (in case scaffolding hid it)
    void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    void* mi_SetActive = cGO ? FindMethod(cGO, "SetActive", 1) : nullptr;
    if (mi_SetActive) {
        bool bTrue = true;
        void* aArgs[1] = { &bTrue };
        il2cpp_runtime_invoke(mi_SetActive, go, aArgs, nullptr);
    }
}

static void CompleteAllCastlesInScene(void* cCastle) {
    if (!cCastle || !fn_FindAll) return;
    void* tCastle = il2cpp_type_get_object(il2cpp_class_get_type(cCastle));
    if (!tCastle) return;
    void* arr = fn_FindAll(tCastle, mi_FindAll);
    if (!arr) return;
    unsigned count = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);
    for (unsigned i = 0; i < count; i++) {
        if (items[i] && IsUnityObjectAlive(items[i])) {
            CompleteCastleBuildAndSilence(items[i]);
        }
    }
}

static void DoInstantCastleUpgrade() {
    EnsureAttached();

    DWORD now = GetTickCount();
    if (s_lastCastleUpgradeTick != 0 && (now - s_lastCastleUpgradeTick) < 1500) {
        float remaining = (1500 - (now - s_lastCastleUpgradeTick)) / 1000.0f;
        LogAction("CastleUpgrade", LogType::Info, "Castle upgrade cooling down! Please wait %.1f s...", remaining);
        return;
    }

    void* cCastle = FindClass("Assembly-CSharp", "", "Castle");
    void* cPayableUpgrade = FindClass("Assembly-CSharp", "", "PayableUpgrade");
    if (!cPayableUpgrade) {
        LogAction("CastleUpgrade", LogType::Error, "PayableUpgrade class not found");
        return;
    }
    void* mi_UpgradeNow = FindMethod(cPayableUpgrade, "UpgradeNow", 0);
    if (!mi_UpgradeNow) {
        LogAction("CastleUpgrade", LogType::Error, "PayableUpgrade.UpgradeNow method not found");
        return;
    }
    void* mi_HasUpgrade = FindMethod(cPayableUpgrade, "HasUpgrade", 0);
    size_t off_nextPrefab = FieldOffset(cPayableUpgrade, "nextPrefab");

    // 1. Try Castle
    bool castleFoundInScene = false;
    if (cCastle && fn_FindAll) {
        void* tCastle = il2cpp_type_get_object(il2cpp_class_get_type(cCastle));
        void* arr = fn_FindAll(tCastle, mi_FindAll);
        if (arr && il2cpp_array_length(arr) > 0) {
            castleFoundInScene = true;
            unsigned count = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < count; i++) {
                if (!items[i] || !IsUnityObjectAlive(items[i])) continue;

                // Stop any ongoing construction sound and finish current tier build before upgrading!
                // This prevents ConstructionBuildingComponent.OnDestroy() from orphaning a looping _buildSoundPlaying AudioEmitter!
                CompleteCastleBuildAndSilence(items[i]);

                size_t off_pu = FieldOffset(cCastle, "_payableUpgrade");
                void* pu = off_pu ? *(void**)((char*)items[i] + off_pu) : nullptr;
                if (!pu && fn_get_gameObject && fn_GetComponent) {
                    void* go = fn_get_gameObject(items[i], mi_get_gameObject);
                    if (go) {
                        pu = fn_GetComponent(go, il2cpp_type_get_object(il2cpp_class_get_type(cPayableUpgrade)), mi_GetComponent);
                    }
                }
                if (pu) {
                    // Check if HasUpgrade returns false
                    if (mi_HasUpgrade) {
                        void* exc = nullptr;
                        void* res = il2cpp_runtime_invoke(mi_HasUpgrade, pu, nullptr, &exc);
                        if (!exc && res) {
                            bool hasUp = *(bool*)il2cpp_object_unbox(res);
                            if (!hasUp) {
                                LogAction("CastleUpgrade", LogType::Info, "Castle has reached MAXIMUM level! No further upgrades available.");
                                return;
                            }
                        }
                    }

                    // Check if nextPrefab is null
                    if (off_nextPrefab) {
                        void* nextPrefab = *(void**)((char*)pu + off_nextPrefab);
                        if (!nextPrefab) {
                            LogAction("CastleUpgrade", LogType::Info, "Castle has reached MAXIMUM level! No further upgrades available.");
                            return;
                        }
                    }

                    void* exc = nullptr;
                    il2cpp_runtime_invoke(mi_UpgradeNow, pu, nullptr, &exc);
                    if (!exc) {
                        // Immediately complete construction on the newly spawned Castle tier so NeedsMoreWork is false
                        // before Start()/InitializeBuild() runs on the next frame (prevents builders from hammering Keep/Iron Keep)!
                        CompleteAllCastlesInScene(cCastle);
                        s_lastCastleUpgradeTick = GetTickCount();
                        extern void InvalidateMapPois();
                        InvalidateMapPois();
                        LogAction("CastleUpgrade", LogType::Success, "Castle upgraded immediately to next tier!");
                        return;
                    }
                }
            }

            // A Castle exists in the scene but could not be upgraded (already max level or busy)
            // NEVER fall through to Campfire when a Castle already exists!
            LogAction("CastleUpgrade", LogType::Info, "Castle is at maximum level or cannot be upgraded further.");
            return;
        }
    }

    // 2. Try Campfire ONLY if no Castle exists on island (day 1 initial raw campfire start)
    if (!castleFoundInScene) {
        void* cCamp = FindClass("Assembly-CSharp", "", "Campfire");
        if (cCamp && fn_FindAll) {
            void* tCamp = il2cpp_type_get_object(il2cpp_class_get_type(cCamp));
            void* arr = fn_FindAll(tCamp, mi_FindAll);
            if (arr && il2cpp_array_length(arr) > 0) {
                unsigned count = il2cpp_array_length(arr);
                void** items = (void**)((char*)arr + 0x20);
                for (unsigned i = 0; i < count; i++) {
                    if (!items[i]) continue;
                    if (fn_get_gameObject && fn_GetComponent) {
                        void* go = fn_get_gameObject(items[i], mi_get_gameObject);
                        if (go) {
                            void* pu = fn_GetComponent(go, il2cpp_type_get_object(il2cpp_class_get_type(cPayableUpgrade)), mi_GetComponent);
                            if (pu) {
                                void* exc = nullptr;
                                il2cpp_runtime_invoke(mi_UpgradeNow, pu, nullptr, &exc);
                                if (!exc) {
                                    CompleteAllCastlesInScene(cCastle);
                                    InvalidateMapPois();
                                    s_lastCastleUpgradeTick = GetTickCount();
                                    LogAction("CastleUpgrade", LogType::Success, "Campfire upgraded immediately to Castle!");
                                    return;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    LogAction("CastleUpgrade", LogType::Error, "No upgradeable Castle or Campfire found in scene");
}

void InstantCastleUpgrade() {
    QueueAction([]() { DoInstantCastleUpgrade(); });
}

static void* GetKingdomInstance() {
    EnsureAttached();
    void* inst = GetManagersInstance();
    if (inst) {
        static void* cMgr = nullptr;
        static void* mi_get_k = nullptr;
        static size_t off_k = 0;
        static bool s_kInited = false;
        if (!s_kInited) {
            cMgr = FindClass("Assembly-CSharp", "", "Managers");
            if (cMgr) {
                mi_get_k = FindMethod(cMgr, "get_kingdom", 0);
                off_k = FieldOffset(cMgr, "kingdom");
                if (!off_k) off_k = FieldOffset(cMgr, "_kingdom");
            }
            s_kInited = true;
        }
        if (mi_get_k) {
            typedef void* (*t_GetK)(void*, const void*);
            void* k = ((t_GetK)MethodPtr(mi_get_k))(inst, mi_get_k);
            if (k) return k;
        }
        if (off_k) {
            void* k = *(void**)((char*)inst + off_k);
            if (k) return k;
        }
    }
    static void* tK = nullptr;
    if (!tK) {
        void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        if (cKingdom) tK = il2cpp_type_get_object(il2cpp_class_get_type(cKingdom));
    }
    if (tK && fn_FindAll) {
        void* arr = fn_FindAll(tK, mi_FindAll);
        if (arr && il2cpp_array_length(arr) > 0) {
            return *(void**)((char*)arr + 0x20);
        }
    }
    return nullptr;
}

bool IsStoneTechUnlocked() {
    EnsureAttached();
    void* k = GetKingdomInstance();
    if (!k) return false;
    static void* cKingdom = nullptr;
    static size_t off_stone = 0;
    static bool inited = false;
    if (!inited) {
        cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        if (cKingdom) off_stone = FieldOffset(cKingdom, "clientsideStoneTechCapture");
        inited = true;
    }
    if (off_stone) {
        return *(bool*)((char*)k + off_stone);
    }
    return false;
}

bool IsIronTechUnlocked() {
    EnsureAttached();
    void* k = GetKingdomInstance();
    if (!k) return false;
    static void* cKingdom = nullptr;
    static size_t off_iron = 0;
    static bool inited = false;
    if (!inited) {
        cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
        if (cKingdom) off_iron = FieldOffset(cKingdom, "clientsideIronTechCapture");
        inited = true;
    }
    if (off_iron) {
        return *(bool*)((char*)k + off_iron);
    }
    return false;
}

static void DoSetTechAge(int targetAge, bool unlock) {
    EnsureAttached();
    void* k = GetKingdomInstance();
    if (!k) {
        LogAction("Technology", LogType::Error, "Cannot set tech: Kingdom instance null");
        return;
    }

    void* cKingdom = FindClass("Assembly-CSharp", "", "Kingdom");
    if (!cKingdom) return;

    size_t off_stone = FieldOffset(cKingdom, "clientsideStoneTechCapture");
    size_t off_iron  = FieldOffset(cKingdom, "clientsideIronTechCapture");
    void* mi_SetMinTech = FindMethod(cKingdom, "SetMinimumTechAge", 1);
    void* mi_SetCampBG  = FindMethod(cKingdom, "SetCampBGActive", 1);

    // targetAge: 2 = Stone, 3 = Iron
    int newAge = unlock ? targetAge : (targetAge == 3 ? 2 : 1);

    if (unlock) {
        if (targetAge >= 2 && off_stone) *(bool*)((char*)k + off_stone) = true;
        if (targetAge >= 3 && off_iron)  *(bool*)((char*)k + off_iron)  = true;
    } else {
        if (targetAge == 3 && off_iron)  *(bool*)((char*)k + off_iron)  = false;
        if (targetAge == 2) {
            if (off_stone) *(bool*)((char*)k + off_stone) = false;
            if (off_iron)  *(bool*)((char*)k + off_iron)  = false;
        }
    }

    if (mi_SetMinTech) {
        void* args[1] = { &newAge };
        void* exc = nullptr;
        il2cpp_runtime_invoke(mi_SetMinTech, k, args, &exc);
    }

    if (mi_SetCampBG) {
        void* args[1] = { &newAge };
        void* exc = nullptr;
        il2cpp_runtime_invoke(mi_SetCampBG, k, args, &exc);
    }

    // Also trigger DebugTools if present
    void* cDT = FindClass("Assembly-CSharp", "", "DebugTools");
    if (cDT && fn_FindAll) {
        void* tDT = il2cpp_type_get_object(il2cpp_class_get_type(cDT));
        if (tDT) {
            void* arr = fn_FindAll(tDT, mi_FindAll);
            if (arr && il2cpp_array_length(arr) > 0) {
                void* dt = *(void**)((char*)arr + 0x20);
                if (dt) {
                    const char* mName = (targetAge == 3) ? "OnButtonSetTechAgeIron" : "OnButtonSetTechAgeStone";
                    void* mi_btn = FindMethod(cDT, mName, 0);
                    if (mi_btn && unlock) {
                        void* exc = nullptr;
                        il2cpp_runtime_invoke(mi_btn, dt, nullptr, &exc);
                    }
                }
            }
        }
    }

    LogAction("Technology", LogType::Success, "%s Tech %s (Age: %d)",
              targetAge == 3 ? "Iron / Metal" : "Stone",
              unlock ? "ACTIVATED" : "DEACTIVATED", newAge);
}

void SetStoneTechUnlocked(bool unlock) {
    QueueAction([unlock]() { DoSetTechAge(2, unlock); });
}

void SetIronTechUnlocked(bool unlock) {
    QueueAction([unlock]() { DoSetTechAge(3, unlock); });
}

// Event-driven SiegeWeaponCache (Ballista & Catapult OnEnable / OnDisable)
static SRWLOCK s_siegeCacheLock = SRWLOCK_INIT;
static std::unordered_set<void*> s_liveBallistas;
static std::unordered_set<void*> s_liveCatapults;
static void* s_siegeSeededKingdom = nullptr;

typedef void (*t_SiegeLifecycle)(void* self, const void* mi);
static t_SiegeLifecycle o_BallistaOnEnable  = nullptr;
static t_SiegeLifecycle o_BallistaOnDisable = nullptr;
static t_SiegeLifecycle o_CatapultOnEnable  = nullptr;
static t_SiegeLifecycle o_CatapultOnDisable = nullptr;

static void hk_BallistaOnEnable(void* self, const void* mi) {
    if (o_BallistaOnEnable) o_BallistaOnEnable(self, mi);
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_siegeCacheLock);
        s_liveBallistas.insert(self);
        ReleaseSRWLockExclusive(&s_siegeCacheLock);
    }
}

static void hk_BallistaOnDisable(void* self, const void* mi) {
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_siegeCacheLock);
        s_liveBallistas.erase(self);
        ReleaseSRWLockExclusive(&s_siegeCacheLock);
    }
    if (o_BallistaOnDisable) o_BallistaOnDisable(self, mi);
}

static void hk_CatapultOnEnable(void* self, const void* mi) {
    if (o_CatapultOnEnable) o_CatapultOnEnable(self, mi);
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_siegeCacheLock);
        s_liveCatapults.insert(self);
        ReleaseSRWLockExclusive(&s_siegeCacheLock);
    }
}

static void hk_CatapultOnDisable(void* self, const void* mi) {
    if (self && !g_isExiting) {
        AcquireSRWLockExclusive(&s_siegeCacheLock);
        s_liveCatapults.erase(self);
        ReleaseSRWLockExclusive(&s_siegeCacheLock);
    }
    if (o_CatapultOnDisable) o_CatapultOnDisable(self, mi);
}

static void SeedSiegeCacheIfNeeded() {
    void* k = GetKingdomInstance();
    if (!k || k == s_siegeSeededKingdom) return;
    s_siegeSeededKingdom = k;

    static void* s_typeBallista = nullptr;
    static void* s_typeCatapult = nullptr;
    if (!s_typeBallista) {
        void* cB = FindClass("Assembly-CSharp", "", "Ballista");
        if (cB) s_typeBallista = il2cpp_type_get_object(il2cpp_class_get_type(cB));
    }
    if (!s_typeCatapult) {
        void* cC = FindClass("Assembly-CSharp", "", "Catapult");
        if (cC) s_typeCatapult = il2cpp_type_get_object(il2cpp_class_get_type(cC));
    }

    std::unordered_set<void*> foundB;
    std::unordered_set<void*> foundC;
    if (s_typeBallista && fn_FindAll) {
        void* arr = fn_FindAll(s_typeBallista, mi_FindAll);
        if (arr) {
            unsigned count = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < count; i++) {
                if (items[i] && IsUnityObjectAlive(items[i])) foundB.insert(items[i]);
            }
        }
    }
    if (s_typeCatapult && fn_FindAll) {
        void* arr = fn_FindAll(s_typeCatapult, mi_FindAll);
        if (arr) {
            unsigned count = il2cpp_array_length(arr);
            void** items = (void**)((char*)arr + 0x20);
            for (unsigned i = 0; i < count; i++) {
                if (items[i] && IsUnityObjectAlive(items[i])) foundC.insert(items[i]);
            }
        }
    }

    AcquireSRWLockExclusive(&s_siegeCacheLock);
    for (void* b : foundB) s_liveBallistas.insert(b);
    for (void* c : foundC) s_liveCatapults.insert(c);
    ReleaseSRWLockExclusive(&s_siegeCacheLock);
}

void GetActiveSiegeWeapons(std::vector<void*>& outWeapons) {
    SeedSiegeCacheIfNeeded();
    std::vector<void*> snapB, snapC;
    AcquireSRWLockShared(&s_siegeCacheLock);
    snapB.assign(s_liveBallistas.begin(), s_liveBallistas.end());
    snapC.assign(s_liveCatapults.begin(), s_liveCatapults.end());
    ReleaseSRWLockShared(&s_siegeCacheLock);

    std::vector<void*> deadB, deadC;
    for (void* b : snapB) {
        if (!b || !IsUnityObjectAlive(b)) deadB.push_back(b);
        else outWeapons.push_back(b);
    }
    for (void* c : snapC) {
        if (!c || !IsUnityObjectAlive(c)) deadC.push_back(c);
        else outWeapons.push_back(c);
    }
    if (!deadB.empty() || !deadC.empty()) {
        AcquireSRWLockExclusive(&s_siegeCacheLock);
        for (void* b : deadB) s_liveBallistas.erase(b);
        for (void* c : deadC) s_liveCatapults.erase(c);
        ReleaseSRWLockExclusive(&s_siegeCacheLock);
    }
}

// File-scope transition-resettable caches for siege & camp rate updates
static bool  s_ballistaBuffed = false;
static DWORD s_lastBallistaTick = 0;
static float s_lastBallistaReload = -1.0f;
static float s_lastBallistaFlight = -1.0f;
static int   s_baseReloadWork = 0;
static float s_baseShootForce = 0.0f;

static bool  s_catapultBuffed = false;
static DWORD s_lastCatapultTick = 0;
static float s_lastCatapultReload = -1.0f;
static float s_lastCatapultFlight = -1.0f;
static float s_baseCrankRate = 0.0f;
static float s_baseSpeedPerWorker = 0.0f;
static float s_baseCrankRateInc = 0.0f;
static float s_baseScanRange = 0.0f;

static float s_lastCampAppliedRate = -1.0f;
static DWORD s_lastCampTick = 0;
static float s_baseCampSpawnInterval = 0.0f;

struct KnightBaseline {
    int maxArchers = 4;
    int coinCapacity = 5;
    int initialHp = 5;
};
static std::unordered_map<void*, KnightBaseline> s_knightBaselines;
static bool  s_knightsBuffed = false;
static int   s_lastKnightArchers = -1;
static int   s_lastKnightCoins = -1;
static int   s_lastKnightHp = -1;
static DWORD s_lastKnightTick = 0;

// Baselines for the 6 Lab unit/world buff toggles
struct FarmBaseline { int farmPoints; int coinYield; };
static std::unordered_map<void*, FarmBaseline> s_farmBaselines;
static bool  s_farmBuffed = false;
static DWORD s_lastFarmTick = 0;

struct AnimalPopBaseline {
    float density;
    float winterDefault;
    float winterSpecial;
    float updateInterval;
    float actualUpdateInterval;
};
static std::unordered_map<void*, AnimalPopBaseline> s_animalBaselines;
static bool  s_animalBuffed = false;
static DWORD s_lastAnimalTick = 0;

struct BerserkerBaseline {
    float walkSpeed;
    float runSpeed;
    int   attackDamage;
    float attackCooldown;
    int   leapDamage;
    float leapCooldown;
};
static std::unordered_map<void*, BerserkerBaseline> s_berserkerBaselines;
static bool  s_berserkerBuffed = false;
static DWORD s_lastBerserkerTick = 0;

struct NinjaBaseline {
    float strikeCooldown;
    float starReloadTime;
    int   numStars;
    int   attackDamage;
};
static std::unordered_map<void*, NinjaBaseline> s_ninjaBaselines;
static bool  s_ninjaBuffed = false;
static DWORD s_lastNinjaTick = 0;

static std::unordered_map<void*, float> s_citizenHouseBaselines;
static bool  s_citizenHouseBuffed = false;
static DWORD s_lastCitizenHouseTick = 0;

static std::unordered_map<void*, int> s_chargeDmgBaselines;
static bool  s_chargeDmgBuffed = false;
static DWORD s_lastChargeDmgTick = 0;

static std::unordered_map<void*, uint8_t> s_dmgKindCache; // 1=Wall, 2=Enemy, 3=Friendly, 4=Neutral

void ResetLabTransitionCaches() {
    s_dmgKindCache.clear();
    s_knightBaselines.clear();
    s_knightsBuffed = false;
    s_lastKnightTick = 0;

    s_farmBaselines.clear();
    s_farmBuffed = false;
    s_lastFarmTick = 0;

    s_animalBaselines.clear();
    s_animalBuffed = false;
    s_lastAnimalTick = 0;

    s_berserkerBaselines.clear();
    s_berserkerBuffed = false;
    s_lastBerserkerTick = 0;

    s_ninjaBaselines.clear();
    s_ninjaBuffed = false;
    s_lastNinjaTick = 0;

    s_citizenHouseBaselines.clear();
    s_citizenHouseBuffed = false;
    s_lastCitizenHouseTick = 0;

    s_chargeDmgBaselines.clear();
    s_chargeDmgBuffed = false;
    s_lastChargeDmgTick = 0;

    s_ballistaBuffed = false;
    s_lastBallistaTick = 0;
    s_lastBallistaReload = -1.0f;
    s_lastBallistaFlight = -1.0f;
    s_baseReloadWork = 0;
    // Note: s_baseShootForce is intentionally NOT zeroed here because BoltData is a shared prefab asset
    // that persists across island transitions; zeroing it would re-capture the already-scaled value.

    s_catapultBuffed = false;
    s_lastCatapultTick = 0;
    s_lastCatapultReload = -1.0f;
    s_lastCatapultFlight = -1.0f;
    s_baseCrankRate = 0.0f;
    s_baseSpeedPerWorker = 0.0f;
    s_baseCrankRateInc = 0.0f;
    s_baseScanRange = 0.0f;

    s_lastCampAppliedRate = -1.0f;
    s_lastCampTick = 0;
    s_baseCampSpawnInterval = 0.0f;

    AcquireSRWLockExclusive(&s_siegeCacheLock);
    s_liveBallistas.clear();
    s_liveCatapults.clear();
    s_siegeSeededKingdom = nullptr;
    ReleaseSRWLockExclusive(&s_siegeCacheLock);
}

void UpdateBallistaBoost() {
    if (!g_config.ballistaBoost && !s_ballistaBuffed) return;

    DWORD now = GetTickCount();
    bool settingsChanged = (s_ballistaBuffed != g_config.ballistaBoost) ||
                           (std::abs(g_config.ballistaReloadMult - s_lastBallistaReload) > 0.01f) ||
                           (std::abs(g_config.ballistaFlightMult - s_lastBallistaFlight) > 0.01f);
    if (!settingsChanged && now - s_lastBallistaTick < 3000) return;

    EnsureAttached();
    static void* s_classBallista = nullptr;
    static size_t off_reloadWork = 0;
    static size_t off_currentWork = 0;
    static size_t off_boltPrefab = 0;
    static size_t off_boltData = 0;
    static size_t off_shootForce = 0;
    static bool s_fieldsInited = false;

    if (!s_fieldsInited) {
        s_classBallista = FindClass("Assembly-CSharp", "", "Ballista");
        if (s_classBallista) {
            off_reloadWork = FieldOffset(s_classBallista, "reloadWork");
            off_currentWork = FieldOffset(s_classBallista, "_currentWork");
            off_boltPrefab = FieldOffset(s_classBallista, "boltPrefab");
        }
        void* cBolt = FindClass("Assembly-CSharp", "", "Bolt");
        if (cBolt) {
            off_boltData = FieldOffset(cBolt, "_boltData");
        }
        void* cBoltData = FindClass("Assembly-CSharp", "", "BoltData");
        if (cBoltData) {
            off_shootForce = FieldOffset(cBoltData, "_shootForce");
        }
        s_fieldsInited = (s_classBallista != nullptr && off_reloadWork != 0);
    }

    if (!s_fieldsInited) return;

    SeedSiegeCacheIfNeeded();
    s_lastBallistaTick = now;
    s_lastBallistaReload = g_config.ballistaReloadMult;
    s_lastBallistaFlight = g_config.ballistaFlightMult;

    std::vector<void*> ballistas;
    AcquireSRWLockExclusive(&s_siegeCacheLock);
    for (auto it = s_liveBallistas.begin(); it != s_liveBallistas.end(); ) {
        if (!*it || !IsUnityObjectAlive(*it)) {
            it = s_liveBallistas.erase(it);
            continue;
        }
        ballistas.push_back(*it);
        ++it;
    }
    ReleaseSRWLockExclusive(&s_siegeCacheLock);

    for (void* item : ballistas) {
        if (!item || !IsUnityObjectAlive(item)) continue;

        // Base reloadWork baseline
        int curReload = *(int*)((char*)item + off_reloadWork);
        if (s_baseReloadWork == 0 && curReload > 0) {
            s_baseReloadWork = curReload;
        }

        if (g_config.ballistaBoost && s_baseReloadWork > 0) {
            float mult = g_config.ballistaReloadMult;
            if (mult < 0.25f) mult = 0.25f; // Sane lower bound prevents machine-gun rapid fire
            int targetWork = (int)((float)s_baseReloadWork * mult);
            if (targetWork < 2) targetWork = 2; // Keep >= 2 so builder crank loop always completes cleanly (#44)
            *(int*)((char*)item + off_reloadWork) = targetWork;
            // Prevent craftsman from getting stuck if _currentWork was already >= newly lowered reloadWork (#44)
            if (off_currentWork) {
                int* pCurWork = (int*)((char*)item + off_currentWork);
                if (*pCurWork >= targetWork) {
                    *pCurWork = targetWork - 1;
                }
            }
        } else if (s_baseReloadWork > 0) {
            *(int*)((char*)item + off_reloadWork) = s_baseReloadWork;
        }

        // Bolt projectile speed
        if (off_boltPrefab && off_boltData && off_shootForce) {
            void* bolt = *(void**)((char*)item + off_boltPrefab);
            if (bolt) {
                void* bData = *(void**)((char*)bolt + off_boltData);
                if (bData) {
                    float curForce = *(float*)((char*)bData + off_shootForce);
                    if (s_baseShootForce == 0.0f && curForce > 0.0f) {
                        s_baseShootForce = curForce;
                    }
                    if (g_config.ballistaBoost && s_baseShootForce > 0.0f) {
                        float fMult = g_config.ballistaFlightMult;
                        if (fMult < 0.2f) fMult = 1.0f;
                        *(float*)((char*)bData + off_shootForce) = s_baseShootForce * fMult;
                    } else if (s_baseShootForce > 0.0f) {
                        *(float*)((char*)bData + off_shootForce) = s_baseShootForce;
                    }
                }
            }
        }
    }
    s_ballistaBuffed = g_config.ballistaBoost;
}

void UpdateCatapultBoost() {
    static bool s_catapultFireApplied = false;
    if (!g_config.catapultBoost && !s_catapultBuffed && !g_config.catapultFireBarrels && !s_catapultFireApplied) return;

    DWORD now = GetTickCount();
    bool fireChanged = (s_catapultFireApplied != g_config.catapultFireBarrels);
    bool settingsChanged = (s_catapultBuffed != g_config.catapultBoost) || fireChanged ||
                           (std::abs(g_config.catapultReloadMult - s_lastCatapultReload) > 0.01f) ||
                           (std::abs(g_config.catapultFlightMult - s_lastCatapultFlight) > 0.01f);
    if (!settingsChanged && now - s_lastCatapultTick < 3000) return;

    EnsureAttached();
    static void* s_classCatapult = nullptr;
    static size_t off_crankRate = 0;
    static size_t off_speedPerWorker = 0;
    static size_t off_crankRateInc = 0;
    static size_t off_crankRateForm = 0;
    static size_t off_scanRange = 0;
    static size_t off_scanRangeForm = 0;
    static size_t off_fireAttacks = 0;
    static size_t off_curIsOil = 0;
    static void*  mi_queueOilBarrel = nullptr;
    static bool s_catFieldsInited = false;

    if (!s_catFieldsInited) {
        s_classCatapult = FindClass("Assembly-CSharp", "", "Catapult");
        if (s_classCatapult) {
            off_crankRate = FieldOffset(s_classCatapult, "crankRate");
            if (!off_crankRate) off_crankRate = FieldOffset(s_classCatapult, "_crankRate");
            off_speedPerWorker = FieldOffset(s_classCatapult, "_speedPerWorker");
            if (!off_speedPerWorker) off_speedPerWorker = FieldOffset(s_classCatapult, "speedPerWorker");
            off_crankRateInc = FieldOffset(s_classCatapult, "crankRateIncrease");
            if (!off_crankRateInc) off_crankRateInc = FieldOffset(s_classCatapult, "_crankRateIncrease");
            off_crankRateForm = FieldOffset(s_classCatapult, "crankRateFormation");
            if (!off_crankRateForm) off_crankRateForm = FieldOffset(s_classCatapult, "_crankRateFormation");
            off_scanRange = FieldOffset(s_classCatapult, "scanRange");
            if (!off_scanRange) off_scanRange = FieldOffset(s_classCatapult, "_scanRange");
            off_scanRangeForm = FieldOffset(s_classCatapult, "scanRangeInFormation");
            if (!off_scanRangeForm) off_scanRangeForm = FieldOffset(s_classCatapult, "_scanRangeInFormation");
            off_fireAttacks = FieldOffset(s_classCatapult, "_fireAttacks");
            off_curIsOil    = FieldOffset(s_classCatapult, "currentLaunchableIsOil");
            mi_queueOilBarrel = FindMethod(s_classCatapult, "QueueOilBarrel", 0);
        }
        s_catFieldsInited = (s_classCatapult != nullptr);
    }

    if (!s_catFieldsInited) return;

    SeedSiegeCacheIfNeeded();
    s_lastCatapultTick = now;
    s_lastCatapultReload = g_config.catapultReloadMult;
    s_lastCatapultFlight = g_config.catapultFlightMult;

    std::vector<void*> catapults;
    AcquireSRWLockExclusive(&s_siegeCacheLock);
    for (auto it = s_liveCatapults.begin(); it != s_liveCatapults.end(); ) {
        if (!*it || !IsUnityObjectAlive(*it)) {
            it = s_liveCatapults.erase(it);
            continue;
        }
        catapults.push_back(*it);
        ++it;
    }
    ReleaseSRWLockExclusive(&s_siegeCacheLock);

    float reloadMult = g_config.catapultReloadMult;
    if (reloadMult < 0.001f) reloadMult = 0.001f;
    float crankSpeedMult = 1.0f / reloadMult;
    if (crankSpeedMult < 1.0f) crankSpeedMult = 1.0f;
    if (crankSpeedMult > 100.0f) crankSpeedMult = 100.0f;

    float rangeMult = (g_config.catapultFlightMult > 0.1f) ? g_config.catapultFlightMult : 1.0f;

    for (void* item : catapults) {
        if (!item || !IsUnityObjectAlive(item)) continue;

        // 1. Catapult crank reload rate
        if (off_crankRate) {
            float cur = *(float*)((char*)item + off_crankRate);
            if (s_baseCrankRate == 0.0f && cur > 0.0f && cur < 500.0f) s_baseCrankRate = cur;
            if (g_config.catapultBoost && s_baseCrankRate > 0.0f) {
                *(float*)((char*)item + off_crankRate) = s_baseCrankRate * crankSpeedMult;
            } else if (s_baseCrankRate > 0.0f) {
                *(float*)((char*)item + off_crankRate) = s_baseCrankRate;
            }
        }

        // 2. Speed per worker on catapult
        if (off_speedPerWorker) {
            float cur = *(float*)((char*)item + off_speedPerWorker);
            if (s_baseSpeedPerWorker == 0.0f && cur > 0.0f && cur < 500.0f) s_baseSpeedPerWorker = cur;
            if (g_config.catapultBoost && s_baseSpeedPerWorker > 0.0f) {
                *(float*)((char*)item + off_speedPerWorker) = s_baseSpeedPerWorker * crankSpeedMult;
            } else if (s_baseSpeedPerWorker > 0.0f) {
                *(float*)((char*)item + off_speedPerWorker) = s_baseSpeedPerWorker;
            }
        }

        // 3. Crank rate increase
        if (off_crankRateInc) {
            float cur = *(float*)((char*)item + off_crankRateInc);
            if (s_baseCrankRateInc == 0.0f && cur > 0.0f && cur < 500.0f) s_baseCrankRateInc = cur;
            if (g_config.catapultBoost && s_baseCrankRateInc > 0.0f) {
                *(float*)((char*)item + off_crankRateInc) = s_baseCrankRateInc * crankSpeedMult;
            } else if (s_baseCrankRateInc > 0.0f) {
                *(float*)((char*)item + off_crankRateInc) = s_baseCrankRateInc;
            }
        }

        // 4. Catapult scan / engagement range
        if (off_scanRange) {
            float cur = *(float*)((char*)item + off_scanRange);
            if (s_baseScanRange == 0.0f && cur > 0.0f && cur < 200.0f) s_baseScanRange = cur;
            if (g_config.catapultBoost && s_baseScanRange > 0.0f) {
                *(float*)((char*)item + off_scanRange) = s_baseScanRange * rangeMult;
            } else if (s_baseScanRange > 0.0f) {
                *(float*)((char*)item + off_scanRange) = s_baseScanRange;
            }
        }
        // 5. Catapult Fire Barrels ammo mode (_fireAttacks)
        if (off_fireAttacks) {
            *(bool*)((char*)item + off_fireAttacks) = g_config.catapultFireBarrels;
            // If newly enabled while a boulder is already loaded, swap it to a fire barrel immediately
            if (g_config.catapultFireBarrels && fireChanged && off_curIsOil && mi_queueOilBarrel) {
                bool isOil = *(bool*)((char*)item + off_curIsOil);
                if (!isOil) {
                    void* exc = nullptr;
                    il2cpp_runtime_invoke(mi_queueOilBarrel, item, nullptr, &exc);
                }
            }
        }
    }

    s_catapultBuffed = g_config.catapultBoost;
    s_catapultFireApplied = g_config.catapultFireBarrels;
}

void StockCatapultBarrels(int count) {
    if (count <= 0) return;
    QueueAction([count]() {
        EnsureAttached();
        SeedSiegeCacheIfNeeded();

        static void* s_cCat = nullptr;
        static void* s_miQueueOil = nullptr;
        if (!s_cCat) {
            s_cCat = FindClass("Assembly-CSharp", "", "Catapult");
            if (s_cCat) s_miQueueOil = FindMethod(s_cCat, "QueueOilBarrel", 0);
        }
        if (!s_miQueueOil) {
            LogAction("Catapult", LogType::Error, "Catapult Fire Barrel API unavailable");
            return;
        }

        std::vector<void*> catapults;
        AcquireSRWLockExclusive(&s_siegeCacheLock);
        for (auto it = s_liveCatapults.begin(); it != s_liveCatapults.end(); ) {
            if (!*it || !IsUnityObjectAlive(*it)) {
                it = s_liveCatapults.erase(it);
                continue;
            }
            catapults.push_back(*it);
            ++it;
        }
        ReleaseSRWLockExclusive(&s_siegeCacheLock);

        if (catapults.empty()) {
            LogAction("Catapult", LogType::Info, "No active catapults found on this island");
            return;
        }

        int stocked = 0;
        for (void* cat : catapults) {
            if (!cat || !IsUnityObjectAlive(cat)) continue;
            for (int i = 0; i < count; ++i) {
                void* exc = nullptr;
                il2cpp_runtime_invoke(s_miQueueOil, cat, nullptr, &exc);
                if (exc) break;
            }
            stocked++;
        }
        LogAction("Catapult", LogType::Success, "Loaded +%d fire barrels onto %d catapult(s)", count, stocked);
    });
}

void UpdateEliteKnights() {
    if (g_isExiting || !g_isGamePlaying) return;
    if (!g_config.eliteKnights && !s_knightsBuffed) return;

    DWORD now = GetTickCount();
    int targetArchers = std::max(4, std::min(20, g_config.knightMaxArchers));
    int targetCoins   = std::max(5, std::min(50, g_config.knightCoinCapacity));
    int targetHp      = std::max(5, std::min(50, g_config.knightShieldHp));

    bool settingsChanged = (s_knightsBuffed != g_config.eliteKnights) ||
                           (targetArchers != s_lastKnightArchers) ||
                           (targetCoins   != s_lastKnightCoins) ||
                           (targetHp      != s_lastKnightHp);
    if (!settingsChanged && (now - s_lastKnightTick < 8000)) return;
    s_lastKnightTick = now;

    EnsureAttached();
    static void*  s_typeKnight = nullptr;
    static size_t off_kMaxArchers = 0;
    static size_t off_kWallet = 0;
    static size_t off_kDamageable = 0;
    static size_t off_kFormation = 0;
    static size_t off_fUnitSpacing = 0;
    static std::unordered_map<void*, std::vector<float>> s_formationSpacingBaselines;
    static size_t off_wTotalCap = 0;
    static size_t off_wCanGrab = 0;
    static void*  mi_wSetCanGrab = nullptr;
    static size_t off_dInitHp = 0;
    static size_t off_dHitPoints = 0;
    static bool   s_kInited = false;
    if (!s_kInited) {
        void* cKnight = FindClass("Assembly-CSharp", "", "Knight");
        if (cKnight) {
            s_typeKnight    = il2cpp_type_get_object(il2cpp_class_get_type(cKnight));
            off_kMaxArchers = FieldOffset(cKnight, "_maxArchers");
            off_kWallet     = FieldOffset(cKnight, "_wallet");
            off_kDamageable = FieldOffset(cKnight, "_damageable");
            off_kFormation  = FieldOffset(cKnight, "_currentFormation");
        }
        void* cFormation = FindClass("Assembly-CSharp", "", "Formation");
        if (cFormation) {
            off_fUnitSpacing = FieldOffset(cFormation, "UnitSpacing");
        }
        void* cWallet = FindClass("Assembly-CSharp", "", "Wallet");
        if (cWallet) {
            off_wTotalCap = FieldOffset(cWallet, "TotalCapacity");
            if (!off_wTotalCap) off_wTotalCap = FieldOffset(cWallet, "_totalCapacity");
            off_wCanGrab  = FieldOffset(cWallet, "<CanGrabCoins>k__BackingField");
            mi_wSetCanGrab = FindMethod(cWallet, "set_CanGrabCoins", 1);
        }
        void* cDmg = FindClass("Assembly-CSharp", "", "Damageable");
        if (cDmg) {
            off_dInitHp    = FieldOffset(cDmg, "initialHitPoints");
            off_dHitPoints = FieldOffset(cDmg, "_hitPoints");
            if (!off_dHitPoints) off_dHitPoints = FieldOffset(cDmg, "hitPoints");
        }
        s_kInited = true;
    }
    if (!s_typeKnight || !fn_FindAll || !mi_FindAll) return;

    // Prune dead baselines
    if (s_knightBaselines.size() > 64) {
        for (auto it = s_knightBaselines.begin(); it != s_knightBaselines.end(); ) {
            if (!it->first || !IsUnityObjectAlive(it->first)) it = s_knightBaselines.erase(it);
            else ++it;
        }
    }

    void* arr = fn_FindAll(s_typeKnight, mi_FindAll);
    if (!arr) return;
    unsigned n = il2cpp_array_length(arr);
    void** items = (void**)((char*)arr + 0x20);

    bool hpIncreased = (g_config.eliteKnights && (targetHp > s_lastKnightHp || !s_knightsBuffed));

    for (unsigned i = 0; i < n; ++i) {
        void* kn = items[i];
        if (!kn || !IsUnityObjectAlive(kn)) continue;

        void* wallet = off_kWallet ? *(void**)((char*)kn + off_kWallet) : nullptr;
        void* dmg    = off_kDamageable ? *(void**)((char*)kn + off_kDamageable) : nullptr;
        if (wallet && !IsUnityObjectAlive(wallet)) wallet = nullptr;
        if (dmg && !IsUnityObjectAlive(dmg)) dmg = nullptr;

        bool isNewKnight = (s_knightBaselines.find(kn) == s_knightBaselines.end());
        if (isNewKnight) {
            KnightBaseline base;
            if (off_kMaxArchers) base.maxArchers = *(int*)((char*)kn + off_kMaxArchers);
            if (wallet && off_wTotalCap) base.coinCapacity = *(int*)((char*)wallet + off_wTotalCap);
            if (dmg && off_dInitHp) base.initialHp = *(int*)((char*)dmg + off_dInitHp);
            s_knightBaselines[kn] = base;
        }
        const KnightBaseline& base = s_knightBaselines[kn];

        if (g_config.eliteKnights) {
            if (off_kMaxArchers) {
                *(int*)((char*)kn + off_kMaxArchers) = targetArchers;
            }
            // Compress Formation.UnitSpacing proportionally when squad > 4 so trailing archers stay inside firing range (#44)
            if (off_kFormation && off_fUnitSpacing) {
                void* form = *(void**)((char*)kn + off_kFormation);
                if (form && IsUnityObjectAlive(form)) {
                    void* spArr = *(void**)((char*)form + off_fUnitSpacing);
                    if (spArr) {
                        unsigned sn = il2cpp_array_length(spArr);
                        if (sn > 0 && sn <= 32) {
                            float* sp = (float*)((char*)spArr + 0x20);
                            auto itSp = s_formationSpacingBaselines.find(form);
                            if (itSp == s_formationSpacingBaselines.end()) {
                                std::vector<float> orig(sp, sp + sn);
                                itSp = s_formationSpacingBaselines.emplace(form, std::move(orig)).first;
                            }
                            float ratio = (targetArchers > 4) ? (4.0f / (float)targetArchers) : 1.0f;
                            const auto& orig = itSp->second;
                            for (unsigned k = 0; k < sn && k < orig.size(); ++k) {
                                float scaled = orig[k] * ratio;
                                if (orig[k] > 0.0f && scaled < 0.25f) scaled = 0.25f;
                                sp[k] = scaled;
                            }
                        }
                    }
                }
            }
            if (wallet && off_wTotalCap) {
                *(int*)((char*)wallet + off_wTotalCap) = targetCoins;
                if (mi_wSetCanGrab) {
                    bool bTrue = true;
                    void* args[1] = { &bTrue };
                    void* exc = nullptr;
                    il2cpp_runtime_invoke(mi_wSetCanGrab, wallet, args, &exc);
                } else if (off_wCanGrab) {
                    *(bool*)((char*)wallet + off_wCanGrab) = true;
                }
            }
            if (dmg) {
                if (off_dInitHp) *(int*)((char*)dmg + off_dInitHp) = targetHp;
                if (off_dHitPoints && (isNewKnight || hpIncreased)) {
                    int curHp = *(int*)((char*)dmg + off_dHitPoints);
                    if (curHp < targetHp) *(int*)((char*)dmg + off_dHitPoints) = targetHp;
                }
            }
        } else {
            // Restore vanilla baseline
            if (off_kMaxArchers && base.maxArchers > 0) {
                *(int*)((char*)kn + off_kMaxArchers) = base.maxArchers;
            }
            if (off_kFormation && off_fUnitSpacing) {
                void* form = *(void**)((char*)kn + off_kFormation);
                if (form && IsUnityObjectAlive(form)) {
                    auto itSp = s_formationSpacingBaselines.find(form);
                    if (itSp != s_formationSpacingBaselines.end()) {
                        void* spArr = *(void**)((char*)form + off_fUnitSpacing);
                        if (spArr) {
                            unsigned sn = il2cpp_array_length(spArr);
                            float* sp = (float*)((char*)spArr + 0x20);
                            const auto& orig = itSp->second;
                            for (unsigned k = 0; k < sn && k < orig.size(); ++k) {
                                sp[k] = orig[k];
                            }
                        }
                    }
                }
            }
            if (wallet && off_wTotalCap && base.coinCapacity > 0) {
                *(int*)((char*)wallet + off_wTotalCap) = base.coinCapacity;
            }
            if (dmg) {
                if (off_dInitHp && base.initialHp > 0) *(int*)((char*)dmg + off_dInitHp) = base.initialHp;
                if (off_dHitPoints && base.initialHp > 0) {
                    int curHp = *(int*)((char*)dmg + off_dHitPoints);
                    if (curHp > base.initialHp) *(int*)((char*)dmg + off_dHitPoints) = base.initialHp;
                }
            }
        }
    }

    s_knightsBuffed     = g_config.eliteKnights;
    s_lastKnightArchers = targetArchers;
    s_lastKnightCoins   = targetCoins;
    s_lastKnightHp      = targetHp;
}

template <typename MapT>
static void PruneDeadUnityKeys(MapT& m, size_t maxSize = 64) {
    if (m.size() <= maxSize) return;
    for (auto it = m.begin(); it != m.end(); ) {
        if (!it->first || !IsUnityObjectAlive(it->first)) it = m.erase(it);
        else ++it;
    }
}

void UpdateLabUnitAndWorldBuffs() {
    if (g_isExiting || !g_isGamePlaying) return;
    if (!fn_FindAll || !mi_FindAll) return;

    DWORD now = GetTickCount();
    // Stagger periodic maintenance scans so at most 1 FindAll runs per tick (toggle flips still apply immediately!)
    static int s_labBuffCursor = 0;
    int activeSlot = (s_labBuffCursor++) % 6;

    // 1. Farm Output Boost (Farmland: 0.5x growth points, 2x coin yield)
    if (g_config.farmOutputBoost || s_farmBuffed) {
        bool changed = (g_config.farmOutputBoost != s_farmBuffed);
        if (changed || (activeSlot == 0 && (now - s_lastFarmTick >= 10000))) {
            s_lastFarmTick = now;
            EnsureAttached();
            static void*  s_typeFarmland = nullptr;
            static size_t off_farmPoints = 0;
            static size_t off_coinYield = 0;
            static bool   s_inited = false;
            if (!s_inited) {
                void* cFarm = FindClass("Assembly-CSharp", "", "Farmland");
                if (cFarm) {
                    s_typeFarmland = il2cpp_type_get_object(il2cpp_class_get_type(cFarm));
                    off_farmPoints = FieldOffset(cFarm, "farmPoints");
                    off_coinYield  = FieldOffset(cFarm, "coinYield");
                }
                s_inited = true;
            }
            if (s_typeFarmland && (off_farmPoints || off_coinYield)) {
                PruneDeadUnityKeys(s_farmBaselines);
                void* arr = fn_FindAll(s_typeFarmland, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* f = items[i];
                        if (!f || !IsUnityObjectAlive(f)) continue;
                        auto it = s_farmBaselines.find(f);
                        if (it == s_farmBaselines.end()) {
                            FarmBaseline b{};
                            b.farmPoints = off_farmPoints ? *(int*)((char*)f + off_farmPoints) : 10;
                            b.coinYield  = off_coinYield  ? *(int*)((char*)f + off_coinYield)  : 4;
                            it = s_farmBaselines.emplace(f, b).first;
                        }
                        const FarmBaseline& b = it->second;
                        if (g_config.farmOutputBoost) {
                            if (off_farmPoints && b.farmPoints > 0)
                                *(int*)((char*)f + off_farmPoints) = std::max(1, b.farmPoints / 2);
                            if (off_coinYield && b.coinYield > 0)
                                *(int*)((char*)f + off_coinYield) = b.coinYield * 2;
                        } else {
                            if (off_farmPoints && b.farmPoints > 0)
                                *(int*)((char*)f + off_farmPoints) = b.farmPoints;
                            if (off_coinYield && b.coinYield > 0)
                                *(int*)((char*)f + off_coinYield) = b.coinYield;
                        }
                    }
                }
            }
            s_farmBuffed = g_config.farmOutputBoost;
        }
    }

    // 2. Animal Spawn Boost (PopulationController: 2.5x density, 0.35x interval)
    if (g_config.animalSpawnBoost || s_animalBuffed) {
        bool changed = (g_config.animalSpawnBoost != s_animalBuffed);
        if (changed || (activeSlot == 1 && (now - s_lastAnimalTick >= 10000))) {
            s_lastAnimalTick = now;
            EnsureAttached();
            static void*  s_typePop = nullptr;
            static size_t off_density = 0;
            static size_t off_winterDef = 0;
            static size_t off_winterSpec = 0;
            static size_t off_updateInt = 0;
            static size_t off_actualInt = 0;
            static bool   s_inited = false;
            if (!s_inited) {
                void* cPop = FindClass("Assembly-CSharp", "", "PopulationController");
                if (cPop) {
                    s_typePop      = il2cpp_type_get_object(il2cpp_class_get_type(cPop));
                    off_density    = FieldOffset(cPop, "density");
                    off_winterDef  = FieldOffset(cPop, "winterDensityDefault");
                    off_winterSpec = FieldOffset(cPop, "winterDensitySpecial");
                    off_updateInt  = FieldOffset(cPop, "updateInterval");
                    off_actualInt  = FieldOffset(cPop, "_actualUpdateInterval");
                }
                s_inited = true;
            }
            if (s_typePop && (off_density || off_actualInt)) {
                PruneDeadUnityKeys(s_animalBaselines);
                void* arr = fn_FindAll(s_typePop, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* p = items[i];
                        if (!p || !IsUnityObjectAlive(p)) continue;
                        auto it = s_animalBaselines.find(p);
                        if (it == s_animalBaselines.end()) {
                            AnimalPopBaseline b{};
                            b.density              = off_density    ? *(float*)((char*)p + off_density)    : 0.027f;
                            b.winterDefault        = off_winterDef  ? *(float*)((char*)p + off_winterDef)  : 0.013f;
                            b.winterSpecial        = off_winterSpec ? *(float*)((char*)p + off_winterSpec) : 0.013f;
                            b.updateInterval       = off_updateInt  ? *(float*)((char*)p + off_updateInt)  : 10.0f;
                            b.actualUpdateInterval = off_actualInt  ? *(float*)((char*)p + off_actualInt)  : 10.0f;
                            it = s_animalBaselines.emplace(p, b).first;
                        }
                        const AnimalPopBaseline& b = it->second;
                        if (g_config.animalSpawnBoost) {
                            if (off_density)    *(float*)((char*)p + off_density)    = b.density * 2.5f;
                            if (off_winterDef)  *(float*)((char*)p + off_winterDef)  = b.winterDefault * 2.5f;
                            if (off_winterSpec) *(float*)((char*)p + off_winterSpec) = b.winterSpecial * 2.5f;
                            if (off_updateInt)  *(float*)((char*)p + off_updateInt)  = std::max(1.0f, b.updateInterval * 0.35f);
                            if (off_actualInt)  *(float*)((char*)p + off_actualInt)  = std::max(1.0f, b.actualUpdateInterval * 0.35f);
                        } else {
                            if (off_density)    *(float*)((char*)p + off_density)    = b.density;
                            if (off_winterDef)  *(float*)((char*)p + off_winterDef)  = b.winterDefault;
                            if (off_winterSpec) *(float*)((char*)p + off_winterSpec) = b.winterSpecial;
                            if (off_updateInt)  *(float*)((char*)p + off_updateInt)  = b.updateInterval;
                            if (off_actualInt)  *(float*)((char*)p + off_actualInt)  = b.actualUpdateInterval;
                        }
                    }
                }
            }
            s_animalBuffed = g_config.animalSpawnBoost;
        }
    }

    // 3. Berserker Rage (Norse Lands Berserker: 1.5x run speed, 2x damage, 0.5x cooldowns)
    if (g_config.berserkerRage || s_berserkerBuffed) {
        bool changed = (g_config.berserkerRage != s_berserkerBuffed);
        if (changed || (activeSlot == 2 && (now - s_lastBerserkerTick >= 10000))) {
            s_lastBerserkerTick = now;
            EnsureAttached();
            static void*  s_typeBerserker = nullptr;
            static size_t off_walk = 0, off_run = 0, off_atkDmg = 0, off_atkCd = 0, off_leapDmg = 0, off_leapCd = 0;
            static bool   s_inited = false;
            if (!s_inited) {
                void* cB = FindClass("Assembly-CSharp", "", "Berserker");
                if (cB) {
                    s_typeBerserker = il2cpp_type_get_object(il2cpp_class_get_type(cB));
                    off_walk    = FieldOffset(cB, "walkSpeed");
                    off_run     = FieldOffset(cB, "runSpeed");
                    off_atkDmg  = FieldOffset(cB, "attackDamage");
                    off_atkCd   = FieldOffset(cB, "attackCooldown");
                    off_leapDmg = FieldOffset(cB, "leapDamage");
                    off_leapCd  = FieldOffset(cB, "leapCooldown");
                }
                s_inited = true;
            }
            if (s_typeBerserker) {
                PruneDeadUnityKeys(s_berserkerBaselines);
                void* arr = fn_FindAll(s_typeBerserker, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* bObj = items[i];
                        if (!bObj || !IsUnityObjectAlive(bObj)) continue;
                        auto it = s_berserkerBaselines.find(bObj);
                        if (it == s_berserkerBaselines.end()) {
                            BerserkerBaseline base{};
                            base.walkSpeed      = off_walk    ? *(float*)((char*)bObj + off_walk)    : 0.0f;
                            base.runSpeed       = off_run     ? *(float*)((char*)bObj + off_run)     : 0.0f;
                            base.attackDamage   = off_atkDmg  ? *(int*)((char*)bObj + off_atkDmg)    : 0;
                            base.attackCooldown = off_atkCd   ? *(float*)((char*)bObj + off_atkCd)   : 0.0f;
                            base.leapDamage     = off_leapDmg ? *(int*)((char*)bObj + off_leapDmg)   : 0;
                            base.leapCooldown   = off_leapCd  ? *(float*)((char*)bObj + off_leapCd)  : 0.0f;
                            it = s_berserkerBaselines.emplace(bObj, base).first;
                        }
                        const BerserkerBaseline& base = it->second;
                        if (g_config.berserkerRage) {
                            if (off_walk    && base.walkSpeed > 0.0f)      *(float*)((char*)bObj + off_walk)    = base.walkSpeed * 1.35f;
                            if (off_run     && base.runSpeed > 0.0f)       *(float*)((char*)bObj + off_run)     = base.runSpeed * 1.5f;
                            if (off_atkDmg  && base.attackDamage > 0)      *(int*)((char*)bObj + off_atkDmg)    = base.attackDamage * 2;
                            if (off_atkCd   && base.attackCooldown > 0.0f) *(float*)((char*)bObj + off_atkCd)   = std::max(0.15f, base.attackCooldown * 0.5f);
                            if (off_leapDmg && base.leapDamage > 0)        *(int*)((char*)bObj + off_leapDmg)   = base.leapDamage * 2;
                            if (off_leapCd  && base.leapCooldown > 0.0f)   *(float*)((char*)bObj + off_leapCd)  = std::max(0.25f, base.leapCooldown * 0.5f);
                        } else {
                            if (off_walk    && base.walkSpeed > 0.0f)      *(float*)((char*)bObj + off_walk)    = base.walkSpeed;
                            if (off_run     && base.runSpeed > 0.0f)       *(float*)((char*)bObj + off_run)     = base.runSpeed;
                            if (off_atkDmg  && base.attackDamage > 0)      *(int*)((char*)bObj + off_atkDmg)    = base.attackDamage;
                            if (off_atkCd   && base.attackCooldown > 0.0f) *(float*)((char*)bObj + off_atkCd)   = base.attackCooldown;
                            if (off_leapDmg && base.leapDamage > 0)        *(int*)((char*)bObj + off_leapDmg)   = base.leapDamage;
                            if (off_leapCd  && base.leapCooldown > 0.0f)   *(float*)((char*)bObj + off_leapCd)  = base.leapCooldown;
                        }
                    }
                }
            }
            s_berserkerBuffed = g_config.berserkerRage;
        }
    }

    // 4. Ninja Speed Boost (Shogun Ninja: 0.5x strike cd, 0.4x star reload, +2 stars, 2x damage)
    if (g_config.ninjaSpeedBoost || s_ninjaBuffed) {
        bool changed = (g_config.ninjaSpeedBoost != s_ninjaBuffed);
        if (changed || (activeSlot == 3 && (now - s_lastNinjaTick >= 10000))) {
            s_lastNinjaTick = now;
            EnsureAttached();
            static void*  s_typeNinja = nullptr;
            static size_t off_strikeCd = 0, off_starReload = 0, off_numStars = 0, off_atkDmg = 0;
            static bool   s_inited = false;
            if (!s_inited) {
                void* cN = FindClass("Assembly-CSharp", "", "Ninja");
                if (cN) {
                    s_typeNinja    = il2cpp_type_get_object(il2cpp_class_get_type(cN));
                    off_strikeCd   = FieldOffset(cN, "_strikeCooldown");
                    off_starReload = FieldOffset(cN, "timeBetweenArrowReloads");
                    off_numStars   = FieldOffset(cN, "numStars");
                    off_atkDmg     = FieldOffset(cN, "attackDamage");
                }
                s_inited = true;
            }
            if (s_typeNinja) {
                PruneDeadUnityKeys(s_ninjaBaselines);
                void* arr = fn_FindAll(s_typeNinja, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* nObj = items[i];
                        if (!nObj || !IsUnityObjectAlive(nObj)) continue;
                        auto it = s_ninjaBaselines.find(nObj);
                        if (it == s_ninjaBaselines.end()) {
                            NinjaBaseline base{};
                            base.strikeCooldown = off_strikeCd   ? *(float*)((char*)nObj + off_strikeCd)   : 0.7f;
                            base.starReloadTime = off_starReload ? *(float*)((char*)nObj + off_starReload) : 12.0f;
                            base.numStars       = off_numStars   ? *(int*)((char*)nObj + off_numStars)     : 3;
                            base.attackDamage   = off_atkDmg     ? *(int*)((char*)nObj + off_atkDmg)       : 0;
                            it = s_ninjaBaselines.emplace(nObj, base).first;
                        }
                        const NinjaBaseline& base = it->second;
                        if (g_config.ninjaSpeedBoost) {
                            if (off_strikeCd   && base.strikeCooldown > 0.0f) *(float*)((char*)nObj + off_strikeCd)   = std::max(0.15f, base.strikeCooldown * 0.5f);
                            if (off_starReload && base.starReloadTime > 0.0f) *(float*)((char*)nObj + off_starReload) = std::max(1.0f, base.starReloadTime * 0.4f);
                            if (off_numStars   && base.numStars > 0)          *(int*)((char*)nObj + off_numStars)     = base.numStars + 2;
                            if (off_atkDmg     && base.attackDamage > 0)      *(int*)((char*)nObj + off_atkDmg)       = base.attackDamage * 2;
                        } else {
                            if (off_strikeCd   && base.strikeCooldown > 0.0f) *(float*)((char*)nObj + off_strikeCd)   = base.strikeCooldown;
                            if (off_starReload && base.starReloadTime > 0.0f) *(float*)((char*)nObj + off_starReload) = base.starReloadTime;
                            if (off_numStars   && base.numStars > 0)          *(int*)((char*)nObj + off_numStars)     = base.numStars;
                            if (off_atkDmg     && base.attackDamage > 0)      *(int*)((char*)nObj + off_atkDmg)       = base.attackDamage;
                        }
                    }
                }
            }
            s_ninjaBuffed = g_config.ninjaSpeedBoost;
        }
    }

    // 5. Rapid Citizen Housing (CitizenHousePayable: 0.25x peasant spawn cooldown)
    if (g_config.rapidCitizenHousing || s_citizenHouseBuffed) {
        bool changed = (g_config.rapidCitizenHousing != s_citizenHouseBuffed);
        if (changed || (activeSlot == 4 && (now - s_lastCitizenHouseTick >= 10000))) {
            s_lastCitizenHouseTick = now;
            EnsureAttached();
            static void*  s_typeHouse = nullptr;
            static size_t off_spawnCd = 0;
            static bool   s_inited = false;
            if (!s_inited) {
                void* cH = FindClass("Assembly-CSharp", "", "CitizenHousePayable");
                if (cH) {
                    s_typeHouse = il2cpp_type_get_object(il2cpp_class_get_type(cH));
                    off_spawnCd = FieldOffset(cH, "_cooldownOfSpawning");
                }
                s_inited = true;
            }
            if (s_typeHouse && off_spawnCd) {
                PruneDeadUnityKeys(s_citizenHouseBaselines);
                void* arr = fn_FindAll(s_typeHouse, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* h = items[i];
                        if (!h || !IsUnityObjectAlive(h)) continue;
                        auto it = s_citizenHouseBaselines.find(h);
                        if (it == s_citizenHouseBaselines.end()) {
                            float baseCd = *(float*)((char*)h + off_spawnCd);
                            it = s_citizenHouseBaselines.emplace(h, baseCd).first;
                        }
                        float baseCd = it->second;
                        if (baseCd > 0.0f) {
                            *(float*)((char*)h + off_spawnCd) = g_config.rapidCitizenHousing
                                ? std::max(1.0f, baseCd * 0.25f)
                                : baseCd;
                        }
                    }
                }
            }
            s_citizenHouseBuffed = g_config.rapidCitizenHousing;
        }
    }

    // 6. Charge Damage Boost (PlayerSteed PushablePusher: 3x charge damage)
    if (g_config.chargeDmgBoost || s_chargeDmgBuffed) {
        bool changed = (g_config.chargeDmgBoost != s_chargeDmgBuffed);
        if (changed || (activeSlot == 5 && (now - s_lastChargeDmgTick >= 10000))) {
            s_lastChargeDmgTick = now;
            EnsureAttached();
            static void*  s_typePusher = nullptr;
            static size_t off_doesDmg = 0;
            static size_t off_dmgSrc = 0;
            static size_t off_damage = 0;
            static bool   s_inited = false;
            if (!s_inited) {
                void* cP = FindClass("Assembly-CSharp", "", "PushablePusher");
                if (cP) {
                    s_typePusher = il2cpp_type_get_object(il2cpp_class_get_type(cP));
                    off_doesDmg  = FieldOffset(cP, "doesDamage");
                    off_dmgSrc   = FieldOffset(cP, "damageSource");
                    off_damage   = FieldOffset(cP, "damage");
                }
                s_inited = true;
            }
            if (s_typePusher && off_doesDmg && off_dmgSrc && off_damage) {
                PruneDeadUnityKeys(s_chargeDmgBaselines);
                void* arr = fn_FindAll(s_typePusher, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    for (unsigned i = 0; i < n; ++i) {
                        void* p = items[i];
                        if (!p || !IsUnityObjectAlive(p)) continue;
                        bool doesDmg = *(bool*)((char*)p + off_doesDmg);
                        int  dmgSrc  = *(int*)((char*)p + off_dmgSrc);
                        // DamageSource.PlayerSteed == 128 — never buff Greed/enemy pushers
                        if (!doesDmg || (dmgSrc & 128) == 0) continue;
                        auto it = s_chargeDmgBaselines.find(p);
                        if (it == s_chargeDmgBaselines.end()) {
                            int baseDmg = *(int*)((char*)p + off_damage);
                            it = s_chargeDmgBaselines.emplace(p, baseDmg).first;
                        }
                        int baseDmg = it->second;
                        if (baseDmg > 0) {
                            *(int*)((char*)p + off_damage) = g_config.chargeDmgBoost ? (baseDmg * 3) : baseDmg;
                        }
                    }
                }
            }
            s_chargeDmgBuffed = g_config.chargeDmgBoost;
        }
    }
}

void UpdateCampSpawnRate() {
    if (g_isExiting || !g_isGamePlaying) return;
    if (s_lastCampAppliedRate >= 0.0f && std::abs(g_config.campSpawnRateMult - s_lastCampAppliedRate) < 0.01f) return;

    DWORD now = GetTickCount();
    if (now - s_lastCampTick < 1000) return;
    s_lastCampTick = now;

    EnsureAttached();
    static void* s_typeCamp = nullptr;
    static size_t off_timeBetweenSpawns = 0;
    static bool s_campInited = false;
    if (!s_campInited) {
        void* cCamp = FindClass("Assembly-CSharp", "", "BeggarCamp");
        if (cCamp) {
            s_typeCamp = il2cpp_type_get_object(il2cpp_class_get_type(cCamp));
            off_timeBetweenSpawns = FieldOffset(cCamp, "timeBetweenSpawns");
            if (!off_timeBetweenSpawns) off_timeBetweenSpawns = FieldOffset(cCamp, "_timeBetweenSpawns");
            if (!off_timeBetweenSpawns) off_timeBetweenSpawns = FieldOffset(cCamp, "spawnInterval");
            if (!off_timeBetweenSpawns) off_timeBetweenSpawns = FieldOffset(cCamp, "spawnCooldown");
            if (!off_timeBetweenSpawns) off_timeBetweenSpawns = FieldOffset(cCamp, "cooldown");
        }
        s_campInited = (s_typeCamp != nullptr && off_timeBetweenSpawns != 0);
    }

    if (!s_campInited || !fn_FindAll) return;
    void* arr = fn_FindAll(s_typeCamp, mi_FindAll);
    if (!arr) return;
    unsigned count = il2cpp_array_length(arr);
    if (count == 0) return;
    void** items = (void**)((char*)arr + 0x20);

    float rate = (g_config.campSpawnRateMult >= 0.2f && g_config.campSpawnRateMult <= 10.0f) ? g_config.campSpawnRateMult : 1.0f;
    bool appliedAny = false;

    for (unsigned i = 0; i < count; i++) {
        if (!items[i] || !IsUnityObjectAlive(items[i])) continue;
        float cur = *(float*)((char*)items[i] + off_timeBetweenSpawns);
        if (s_baseCampSpawnInterval == 0.0f && cur > 1.0f) {
            s_baseCampSpawnInterval = cur;
        }
        if (s_baseCampSpawnInterval > 0.0f) {
            *(float*)((char*)items[i] + off_timeBetweenSpawns) = s_baseCampSpawnInterval / rate;
            appliedAny = true;
        }
    }
    if (appliedAny) {
        s_lastCampAppliedRate = g_config.campSpawnRateMult;
    }

    // 8. Day Time Scale (Director.ClockSpeedModifier — scales day progression without altering animation/physics speed, fixes #42)
    static float s_lastAppliedDayScale = 1.0f;
    static DWORD s_lastDayScaleSync = 0;
    float desiredDayScale = std::clamp(g_config.dayTimeScale, 0.10f, 5.00f);
    if (std::abs(desiredDayScale - s_lastAppliedDayScale) > 0.005f ||
        (std::abs(desiredDayScale - 1.0f) > 0.005f && (now - s_lastDayScaleSync >= 1000))) {
        s_lastDayScaleSync = now;
        void* director = GetDirectorInstance();
        if (director && IsUnityObjectAlive(director)) {
            static void* s_miSetClockSpeed = nullptr;
            static size_t s_offClockSpeed = 0;
            static bool s_clockSpeedInited = false;
            if (!s_clockSpeedInited) {
                void* cDir = FindClass("Assembly-CSharp", "", "Director");
                if (cDir) {
                    s_miSetClockSpeed = FindMethod(cDir, "set_ClockSpeedModifier", 1);
                    s_offClockSpeed = FieldOffset(cDir, "<ClockSpeedModifier>k__BackingField");
                }
                s_clockSpeedInited = true;
            }
            if (s_miSetClockSpeed) {
                void* args[1] = { &desiredDayScale };
                void* exc = nullptr;
                il2cpp_runtime_invoke(s_miSetClockSpeed, director, args, &exc);
                if (!exc) s_lastAppliedDayScale = desiredDayScale;
            } else if (s_offClockSpeed) {
                *(float*)((char*)director + s_offClockSpeed) = desiredDayScale;
                s_lastAppliedDayScale = desiredDayScale;
            }
        }
    }

    // 9. Performance Mode: pause far-off-screen ParticleSystems (>42m from monarch) to reduce late-game CPU stutter (#43)
    static DWORD s_lastPerfParticleTick = 0;
    static bool s_perfWasOn = false;
    if ((g_config.performanceMode && (now - s_lastPerfParticleTick >= 2500)) || (!g_config.performanceMode && s_perfWasOn)) {
        s_lastPerfParticleTick = now;
        bool turningOff = (!g_config.performanceMode && s_perfWasOn);
        s_perfWasOn = g_config.performanceMode;

        static void* s_typePS = nullptr;
        static void* s_miPSPause = nullptr;
        static void* s_miPSPlay = nullptr;
        static void* s_miPSIsPlaying = nullptr;
        static bool  s_psInited = false;
        if (!s_psInited) {
            void* cPS = FindClass("UnityEngine.ParticleSystemModule", "UnityEngine", "ParticleSystem");
            if (cPS) {
                s_typePS = il2cpp_type_get_object(il2cpp_class_get_type(cPS));
                s_miPSPause = FindMethod(cPS, "Pause", 0);
                s_miPSPlay = FindMethod(cPS, "Play", 0);
                s_miPSIsPlaying = FindMethod(cPS, "get_isPlaying", 0);
            }
            s_psInited = true;
        }

        void* player = GetCurrentPlayer();
        if (s_typePS && s_miPSPause && s_miPSPlay && s_miPSIsPlaying && fn_FindAll && fn_get_transform && fn_get_position && player) {
            void* pTr = fn_get_transform(player, mi_get_transform);
            if (pTr) {
                float px = fn_get_position(pTr, mi_get_position).x;
                void* arr = fn_FindAll(s_typePS, mi_FindAll);
                if (arr) {
                    unsigned n = il2cpp_array_length(arr);
                    void** items = (void**)((char*)arr + 0x20);
                    typedef bool (*t_psBool)(void*, const void*);
                    typedef void (*t_psVoid)(void*, const void*);
                    auto fnIsPlaying = (t_psBool)MethodPtr(s_miPSIsPlaying);
                    auto fnPause = (t_psVoid)MethodPtr(s_miPSPause);
                    auto fnPlay = (t_psVoid)MethodPtr(s_miPSPlay);
                    for (unsigned i = 0; i < n && i < 512; i++) {
                        void* ps = items[i];
                        if (!ps || !IsUnityObjectAlive(ps)) continue;
                        void* tr = fn_get_transform(ps, mi_get_transform);
                        if (!tr) continue;
                        float dist = std::abs(fn_get_position(tr, mi_get_position).x - px);
                        if (turningOff) {
                            if (dist < 100.0f && !fnIsPlaying(ps, s_miPSIsPlaying)) {
                                fnPlay(ps, s_miPSPlay);
                            }
                        } else if (dist > 42.0f) {
                            if (fnIsPlaying(ps, s_miPSIsPlaying)) {
                                fnPause(ps, s_miPSPause);
                            }
                        } else if (dist < 35.0f) {
                            if (!fnIsPlaying(ps, s_miPSIsPlaying)) {
                                fnPlay(ps, s_miPSPlay);
                            }
                        }
                    }
                }
            }
        }
    }
}

void ApplyDayTimeScale(float scale) {
    float clamped = std::clamp(scale, 0.10f, 5.00f);
    QueueAction([clamped]() {
        EnsureAttached();
        void* director = GetDirectorInstance();
        if (!director || !IsUnityObjectAlive(director)) return;
        void* cDir = FindClass("Assembly-CSharp", "", "Director");
        if (!cDir) return;
        void* miSet = FindMethod(cDir, "set_ClockSpeedModifier", 1);
        if (miSet) {
            void* args[1] = { (void*)&clamped };
            void* exc = nullptr;
            il2cpp_runtime_invoke(miSet, director, args, &exc);
        } else {
            size_t off = FieldOffset(cDir, "<ClockSpeedModifier>k__BackingField");
            if (off) *(float*)((char*)director + off) = clamped;
        }
    });
}

static size_t off_archerCooldown = 0;
static size_t off_shootCooldownTime = 0;
static size_t off_shootPrepTime = 0;
static size_t off_shootIntervalRange = 0;
static size_t off_shootIntervalRangeFormation = 0;
static size_t off_shootCooldownWithKnightTime = 0;
static size_t off_cooldownReduction = 0;
static size_t off_arrowAttack = 0;
static size_t off_activeArrowAttack = 0;

static size_t off_arrowArcher = 0;
static size_t off_arrowIsFire = 0;
static size_t off_arrowDmgTicks = 0;
static size_t off_arrowDmgPerTick = 0;
static size_t off_arrowDmgDelay = 0;

typedef void (*t_ArrowOnEnable)(void*, const void*);
static t_ArrowOnEnable o_ArrowOnEnable = nullptr;

static void hk_ArrowOnEnable(void* thisPtr, const void* mi) {
    if (!g_isExiting && g_isGamePlaying && thisPtr && g_config.archerFireArrows && off_arrowIsFire) {
        *(bool*)((char*)thisPtr + off_arrowIsFire) = true;
    }
    if (o_ArrowOnEnable) o_ArrowOnEnable(thisPtr, mi);
    if (g_isExiting || !g_isGamePlaying || !thisPtr) return;
    if (g_config.archerFireArrows) {
        if (off_arrowIsFire) {
            *(bool*)((char*)thisPtr + off_arrowIsFire) = true;
        }
        if (off_arrowDmgTicks) {
            int* pTicks = (int*)((char*)thisPtr + off_arrowDmgTicks);
            if (*pTicks <= 0) *pTicks = 5;
        }
        if (off_arrowDmgPerTick) {
            int* pDpt = (int*)((char*)thisPtr + off_arrowDmgPerTick);
            if (*pDpt <= 0) *pDpt = 1;
        }
        if (off_arrowDmgDelay) {
            float* pDelay = (float*)((char*)thisPtr + off_arrowDmgDelay);
            if (*pDelay <= 0.0f) *pDelay = 0.5f;
        }
    }
}

typedef void (*t_ArcherUpdate)(void*, const void*);
static t_ArcherUpdate o_ArcherUpdate = nullptr;

static void hk_ArcherUpdate(void* thisPtr, const void* mi) {
    if (g_isExiting || !g_isGamePlaying || !thisPtr) {
        if (o_ArcherUpdate) o_ArcherUpdate(thisPtr, mi);
        return;
    }

    // Always ensure archers use their native _arrowAttack so AI, aiming, hunting, and animations NEVER freeze
    if (off_arrowAttack && off_activeArrowAttack) {
        void* nativeAtk = *(void**)((char*)thisPtr + off_arrowAttack);
        if (nativeAtk) {
            void* curActive = *(void**)((char*)thisPtr + off_activeArrowAttack);
            if (curActive != nativeAtk) {
                *(void**)((char*)thisPtr + off_activeArrowAttack) = nativeAtk;
            }
        }
    }

    static bool s_prevAnyBoost = false;
    static DWORD s_revertBoostUntil = 0;
    static std::unordered_map<void*, std::pair<bool, DWORD>> s_archerTowerCache;

    DWORD now = GetTickCount();
    bool anyBoost = g_config.archerFireBoost || g_config.towerFireBoost;

    if (!anyBoost && s_prevAnyBoost) s_revertBoostUntil = now + 500;
    s_prevAnyBoost = anyBoost;

    bool doBoostRevert = (!anyBoost && (int)(s_revertBoostUntil - now) > 0);

    // Fast exit when both fire-rate boosts are OFF and no revert needed
    if (!anyBoost && !doBoostRevert) {
        if (!s_archerTowerCache.empty()) s_archerTowerCache.clear();
        if (o_ArcherUpdate) o_ArcherUpdate(thisPtr, mi);
        return;
    }

    auto RevertArcherRates = [&]() {
        if (off_shootCooldownTime) {
            float* pCd = (float*)((char*)thisPtr + off_shootCooldownTime);
            if (*pCd < 1.0f) *pCd = 1.5f;
        }
        if (off_shootCooldownWithKnightTime) {
            float* pCd = (float*)((char*)thisPtr + off_shootCooldownWithKnightTime);
            if (*pCd < 0.9f) *pCd = 1.2f;
        }
        if (off_shootPrepTime) {
            float* pPrep = (float*)((char*)thisPtr + off_shootPrepTime);
            if (*pPrep < 0.35f) *pPrep = 0.45f;
        }
        if (off_shootIntervalRange) {
            Vector2* pRng = (Vector2*)((char*)thisPtr + off_shootIntervalRange);
            if (pRng->x < 0.8f) *pRng = Vector2{ 1.0f, 2.5f };
        }
        if (off_shootIntervalRangeFormation) {
            Vector2* pRng = (Vector2*)((char*)thisPtr + off_shootIntervalRangeFormation);
            if (pRng->x < 0.6f) *pRng = Vector2{ 0.7f, 1.8f };
        }
        if (off_cooldownReduction) {
            float* pRed = (float*)((char*)thisPtr + off_cooldownReduction);
            if (*pRed > 0.2f) *pRed = 0.0f;
        }
    };

    // 2. Tower vs ground fire-rate boost (skip get_transform/get_position unless needed, throttled to 500ms/archer)
    if (anyBoost) {
        bool needElevationCheck = (g_config.archerFireBoost != g_config.towerFireBoost) ||
                                  (fabsf(g_config.archerFireRate - g_config.towerFireRate) > 0.01f);
        bool isTowerArcher = false;
        if (needElevationCheck) {
            if (s_archerTowerCache.size() > 512) s_archerTowerCache.clear();
            auto it = s_archerTowerCache.find(thisPtr);
            if (it != s_archerTowerCache.end() && (now - it->second.second) < 500) {
                isTowerArcher = it->second.first;
            } else if (fn_get_transform && fn_get_position) {
                void* tr = fn_get_transform(thisPtr, mi_get_transform);
                if (tr) {
                    Vector3 pos = fn_get_position(tr, mi_get_position);
                    isTowerArcher = (pos.y >= 1.8f);
                }
                s_archerTowerCache[thisPtr] = { isTowerArcher, now };
            }
        }

        bool boostActive = isTowerArcher ? g_config.towerFireBoost : g_config.archerFireBoost;
        if (boostActive) {
            float mult = isTowerArcher ? g_config.towerFireRate : g_config.archerFireRate;
            if (mult < 1.0f) mult = 1.0f;
            if (mult > 10.0f) mult = 10.0f;

            if (off_shootCooldownTime) *(float*)((char*)thisPtr + off_shootCooldownTime) = 1.5f / mult;
            if (off_shootCooldownWithKnightTime) *(float*)((char*)thisPtr + off_shootCooldownWithKnightTime) = 1.2f / mult;
            if (off_shootPrepTime) *(float*)((char*)thisPtr + off_shootPrepTime) = 0.45f / mult;
            if (off_shootIntervalRange) *(Vector2*)((char*)thisPtr + off_shootIntervalRange) = Vector2{ 1.0f / mult, 2.5f / mult };
            if (off_shootIntervalRangeFormation) *(Vector2*)((char*)thisPtr + off_shootIntervalRangeFormation) = Vector2{ 0.7f / mult, 1.8f / mult };
            if (off_cooldownReduction) *(float*)((char*)thisPtr + off_cooldownReduction) = 0.35f;
        } else {
            RevertArcherRates();
        }
    } else if (doBoostRevert) {
        RevertArcherRates();
    }

    if (o_ArcherUpdate) o_ArcherUpdate(thisPtr, mi);
}

typedef bool (*t_RulerCanActivate)(void*, const void*);
static t_RulerCanActivate o_RulerCanActivate = nullptr;
static bool hk_RulerCanActivate(void* thisPtr, const void* mi) {
    if (g_isExiting) return o_RulerCanActivate ? o_RulerCanActivate(thisPtr, mi) : true;
    if (g_config.noToolCooldowns) return true;
    return o_RulerCanActivate ? o_RulerCanActivate(thisPtr, mi) : true;
}

typedef void (*t_StartRedMoon)(void*, const void*);
static t_StartRedMoon o_StartRedMoon = nullptr;
static void hk_StartRedMoon(void* thisPtr, const void* mi) {
    if (g_isExiting || g_config.bloodMoonDisabled) return;
    if (o_StartRedMoon) o_StartRedMoon(thisPtr, mi);
}

static void* g_typeEnemyLab = nullptr;
static void* g_typeArcherLab = nullptr;
static void* g_typeWorkerLab = nullptr;
static void* g_typeKnightLab = nullptr;
static void* g_typePikemanLab = nullptr;
static void* g_typeFarmerLab = nullptr;
static void* g_typeCharacterLab = nullptr;
static bool s_armyTypesInited = false;

typedef void (*t_DmgReceiveDamage)(void*, int, void*, int, const void*);
static t_DmgReceiveDamage o_DmgReceiveDamage = nullptr;
static void hk_DmgReceiveDamage(void* thisPtr, int damage, void* damager, int damageSource, const void* mi) {
    if (!g_isExiting && g_isGamePlaying && thisPtr && (g_config.indestructibleWalls || g_config.invincibleArmy)) {
        uint8_t kind = 0;
        auto it = s_dmgKindCache.find(thisPtr);
        if (it != s_dmgKindCache.end()) {
            kind = it->second;
        } else if (fn_get_gameObject && fn_GetComponent) {
            void* go = fn_get_gameObject(thisPtr, mi_get_gameObject);
            if (IsUnityObjectAlive(go)) {
                if (!s_armyTypesInited) {
                    void* cEnemy = FindClass("Assembly-CSharp", "", "Enemy");
                    if (cEnemy) g_typeEnemyLab = il2cpp_type_get_object(il2cpp_class_get_type(cEnemy));
                    void* cArcher = FindClass("Assembly-CSharp", "", "Archer");
                    if (cArcher) g_typeArcherLab = il2cpp_type_get_object(il2cpp_class_get_type(cArcher));
                    void* cWorker = FindClass("Assembly-CSharp", "", "Worker");
                    if (cWorker) g_typeWorkerLab = il2cpp_type_get_object(il2cpp_class_get_type(cWorker));
                    void* cKnight = FindClass("Assembly-CSharp", "", "Knight");
                    if (cKnight) g_typeKnightLab = il2cpp_type_get_object(il2cpp_class_get_type(cKnight));
                    void* cPikeman = FindClass("Assembly-CSharp", "", "Pikeman");
                    if (cPikeman) g_typePikemanLab = il2cpp_type_get_object(il2cpp_class_get_type(cPikeman));
                    void* cFarmer = FindClass("Assembly-CSharp", "", "Farmer");
                    if (cFarmer) g_typeFarmerLab = il2cpp_type_get_object(il2cpp_class_get_type(cFarmer));
                    void* cChar = FindClass("Assembly-CSharp", "", "Character");
                    if (cChar) g_typeCharacterLab = il2cpp_type_get_object(il2cpp_class_get_type(cChar));
                    s_armyTypesInited = true;
                }
                if (g_typeWall && fn_GetComponent(go, g_typeWall, mi_GetComponent)) {
                    kind = 1;
                } else if (g_typeEnemyLab && fn_GetComponent(go, g_typeEnemyLab, mi_GetComponent)) {
                    kind = 2;
                } else if ((g_typeCharacterLab && fn_GetComponent(go, g_typeCharacterLab, mi_GetComponent)) ||
                           (g_typeArcherLab    && fn_GetComponent(go, g_typeArcherLab, mi_GetComponent)) ||
                           (g_typeWorkerLab    && fn_GetComponent(go, g_typeWorkerLab, mi_GetComponent)) ||
                           (g_typeKnightLab    && fn_GetComponent(go, g_typeKnightLab, mi_GetComponent)) ||
                           (g_typePikemanLab   && fn_GetComponent(go, g_typePikemanLab, mi_GetComponent)) ||
                           (g_typeFarmerLab    && fn_GetComponent(go, g_typeFarmerLab, mi_GetComponent))) {
                    kind = 3;
                } else {
                    kind = 4;
                }
                if (s_dmgKindCache.size() > 512) s_dmgKindCache.clear();
                s_dmgKindCache[thisPtr] = kind;
            }
        }
        if (kind == 1 && g_config.indestructibleWalls) return;
        if (kind == 3 && g_config.invincibleArmy) return;
    }
    if (o_DmgReceiveDamage) o_DmgReceiveDamage(thisPtr, damage, damager, damageSource, mi);
}

typedef void (*t_CharHandleDamage)(void*, int, void*, int, const void*);
static t_CharHandleDamage o_CharHandleDamage = nullptr;
static void hk_CharHandleDamage(void* thisPtr, int damageMult, void* damager, int dmgSrc, const void* mi) {
    if (!g_isExiting && g_config.invincibleArmy) {
        return; // Friendly army citizens take 0 damage and never drop tools or coins
    }
    if (o_CharHandleDamage) o_CharHandleDamage(thisPtr, damageMult, damager, dmgSrc, mi);
}

void InitLabFeatures() {
    EnsureLabInited();
    void* cArcher = FindClass("Assembly-CSharp", "", "Archer");
    if (cArcher) {
        off_archerCooldown = FieldOffset(cArcher, "_cooldown");
        off_shootCooldownTime = FieldOffset(cArcher, "shootCooldownTime");
        off_shootPrepTime = FieldOffset(cArcher, "shootPrepTime");
        off_shootIntervalRange = FieldOffset(cArcher, "_shootIntervalRange");
        off_shootIntervalRangeFormation = FieldOffset(cArcher, "_shootIntervalRangeFormation");
        off_shootCooldownWithKnightTime = FieldOffset(cArcher, "shootCooldownWithKnightTime");
        off_cooldownReduction = FieldOffset(cArcher, "_cooldownReduction");
        off_arrowAttack = FieldOffset(cArcher, "_arrowAttack");
        if (!off_arrowAttack) off_arrowAttack = FieldOffset(cArcher, "arrowAttack");
        off_activeArrowAttack = FieldOffset(cArcher, "<ActiveArrowAttack>k__BackingField");
        if (!off_activeArrowAttack) off_activeArrowAttack = FieldOffset(cArcher, "_activeArrowAttack");
        if (!off_activeArrowAttack) off_activeArrowAttack = FieldOffset(cArcher, "activeArrowAttack");
        HookMethod(cArcher, "Update", 0, (void*)hk_ArcherUpdate, (void**)&o_ArcherUpdate);
    }

    void* cArrow = FindClass("Assembly-CSharp", "", "Arrow");
    if (cArrow) {
        off_arrowArcher = FieldOffset(cArrow, "archer");
        if (!off_arrowArcher) off_arrowArcher = FieldOffset(cArrow, "_archer");
        off_arrowIsFire = FieldOffset(cArrow, "isFireArrow");
        if (!off_arrowIsFire) off_arrowIsFire = FieldOffset(cArrow, "_isFireArrow");
        off_arrowDmgTicks = FieldOffset(cArrow, "damageTicks");
        if (!off_arrowDmgTicks) off_arrowDmgTicks = FieldOffset(cArrow, "_damageTicks");
        off_arrowDmgPerTick = FieldOffset(cArrow, "damagePerTick");
        if (!off_arrowDmgPerTick) off_arrowDmgPerTick = FieldOffset(cArrow, "_damagePerTick");
        off_arrowDmgDelay = FieldOffset(cArrow, "damageDelayTime");
        if (!off_arrowDmgDelay) off_arrowDmgDelay = FieldOffset(cArrow, "_damageDelayTime");
        HookMethod(cArrow, "OnEnable", 0, (void*)hk_ArrowOnEnable, (void**)&o_ArrowOnEnable);
    }

    void* cRuler = FindClass("Assembly-CSharp", "Rulers", "ItemBasedRulerAbility");
    if (!cRuler) cRuler = FindClass("Assembly-CSharp", "", "ItemBasedRulerAbility");
    if (cRuler) {
        HookMethod(cRuler, "CanActivate", 0, (void*)hk_RulerCanActivate, (void**)&o_RulerCanActivate);
    }

    void* cEnemyMgr = FindClass("Assembly-CSharp", "", "EnemyManager");
    if (cEnemyMgr) {
        HookMethod(cEnemyMgr, "StartRedMoon", 0, (void*)hk_StartRedMoon, (void**)&o_StartRedMoon);
    }

    void* cDmg = FindClass("Assembly-CSharp", "", "Damageable");
    if (cDmg) {
        HookMethod(cDmg, "ReceiveDamage", 3, (void*)hk_DmgReceiveDamage, (void**)&o_DmgReceiveDamage);
    }

    void* cChar = FindClass("Assembly-CSharp", "", "Character");
    if (cChar) {
        HookMethod(cChar, "HandleOnReceiveDamage", 3, (void*)hk_CharHandleDamage, (void**)&o_CharHandleDamage);
    }

    void* cBallista = FindClass("Assembly-CSharp", "", "Ballista");
    if (cBallista) {
        HookMethod(cBallista, "OnEnable", 0, (void*)hk_BallistaOnEnable, (void**)&o_BallistaOnEnable);
        HookMethod(cBallista, "OnDisable", 0, (void*)hk_BallistaOnDisable, (void**)&o_BallistaOnDisable);
    }

    void* cCatapult = FindClass("Assembly-CSharp", "", "Catapult");
    if (cCatapult) {
        HookMethod(cCatapult, "OnEnable", 0, (void*)hk_CatapultOnEnable, (void**)&o_CatapultOnEnable);
        HookMethod(cCatapult, "OnDisable", 0, (void*)hk_CatapultOnDisable, (void**)&o_CatapultOnDisable);
    }
}
