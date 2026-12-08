#include "music_player.h"
#include "cheats.h"
#include "config.h"
#include "il2cpp.h"
#include "i18n.h"

#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <unordered_set>

#include "menu.h"
extern bool g_menuVisible;

namespace {

struct InternalTrack {
    std::string rawName;
    std::string displayName;
    std::string category;
    void* emitter = nullptr;      // Prefab AudioEmitter
    void* defaultClip = nullptr;  // Primary AudioClip
    float durationSec = 0.0f;
};

// Reflection handles
static bool s_musicInited = false;
static bool s_musicInitFailed = false;

static void* s_mi_Managers_get_Inst = nullptr;
static size_t s_off_mgrHolder = 0;
static size_t s_off_mgrAudioMgr = 0;
static size_t s_off_mgrGame = 0;

static size_t s_off_holderMusic = 0;

static void* s_mi_AM_PlayTrack = nullptr;
static void* s_mi_AM_MuteSound = nullptr;
static void* s_mi_AM_MuteNone = nullptr;
static void* s_mi_AM_SetBlockQueued = nullptr;
static void* s_mi_AM_GetBlockQueued = nullptr;
static void* s_mi_AM_SetMusicVol = nullptr;
static void* s_mi_AM_GetMusicVol = nullptr;
static void* s_mi_AM_SetSoundVol = nullptr;
static void* s_mi_AM_GetSoundVol = nullptr;
static size_t s_off_amCurrentEmitter = 0;
static size_t s_off_amQueuedTrack = 0;
static size_t s_off_amMusicVol = 0;
static size_t s_off_amSoundVol = 0;

static size_t s_off_gameVictoryMusic = 0;
static size_t s_off_gameSailAwayMusic = 0;
static void* s_mi_Biome_get_Current = nullptr;
static size_t s_off_biomeIntroSong = 0;

static size_t s_off_aeClips = 0;
static size_t s_off_aeSource = 0;
static void* s_mi_AE_Stop = nullptr;
static void* s_mi_AE_GetIsPlaying = nullptr;
static void* s_mi_AE_GetDefaultClip = nullptr;

static void* s_mi_Obj_GetName = nullptr;
typedef void* (*t_ObjGetName)(void* obj, const void* mi);
static t_ObjGetName s_fn_ObjGetName = nullptr;

static void* s_mi_AS_GetIsPlaying = nullptr;
static void* s_mi_AS_GetTime = nullptr;
static void* s_mi_AS_SetTime = nullptr;
static void* s_mi_AS_SetPitch = nullptr;
static void* s_mi_AS_SetLoop = nullptr;
static void* s_mi_AS_Pause = nullptr;
static void* s_mi_AS_UnPause = nullptr;
static void* s_mi_AS_Stop = nullptr;
static void* s_mi_AS_GetClip = nullptr;
static void* s_mi_AC_GetLength = nullptr;
static void* s_mi_AL_GetPause = nullptr;

typedef bool  (*t_BoolGetter)(void* obj, const void* mi);
typedef float (*t_FloatGetter)(void* obj, const void* mi);
typedef void* (*t_PtrGetter)(void* obj, const void* mi);

static t_BoolGetter  s_fn_AS_GetIsPlaying = nullptr;
static t_FloatGetter s_fn_AS_GetTime      = nullptr;
static t_PtrGetter   s_fn_AS_GetClip      = nullptr;
static t_FloatGetter s_fn_AC_GetLength    = nullptr;
static t_BoolGetter  s_fn_AM_GetBlock     = nullptr;
static t_FloatGetter s_fn_AM_GetMusicVol  = nullptr;
static t_FloatGetter s_fn_AM_GetSoundVol  = nullptr;
static t_BoolGetter  s_fn_AE_GetPlaying   = nullptr;
static t_PtrGetter   s_fn_AE_GetDefClip   = nullptr;

// Runtime state (owned by Unity main thread, mirrored to s_snapshot under s_musicLock)
static SRWLOCK s_musicLock = SRWLOCK_INIT;
static SRWLOCK s_musicActLock = SRWLOCK_INIT;
static std::vector<std::function<void()>> s_musicActions;
static MusicSnapshot s_snapshot;
static std::vector<InternalTrack> s_library;

static void QueueMusicAction(std::function<void()> act) {
    AcquireSRWLockExclusive(&s_musicActLock);
    s_musicActions.push_back(std::move(act));
    ReleaseSRWLockExclusive(&s_musicActLock);
}

static bool DrainMusicActions() {
    std::vector<std::function<void()>> todo;
    AcquireSRWLockExclusive(&s_musicActLock);
    if (!s_musicActions.empty()) {
        todo.swap(s_musicActions);
    }
    ReleaseSRWLockExclusive(&s_musicActLock);
    if (todo.empty()) return false;
    for (auto& fn : todo) {
        if (fn) fn();
    }
    return true;
}

static void* s_lastHolder = nullptr;
static void* s_lastAudioMgr = nullptr;
static void* s_activeEmitter = nullptr;
static void* s_activeSource = nullptr;
static void* s_pausedEmitter = nullptr;
static void* s_pausedSource = nullptr;
static void* s_lastToastEmitter = nullptr;

static int s_lastRequestedIdx = -1;
static bool s_userPaused = false;
static bool s_userStopped = false;
static bool s_wasPlaying = false;
static DWORD s_lastTickMs = 0;
static DWORD s_lastAutoAdvanceMs = 0;
static void* s_lastAppliedSource = nullptr;
static float s_lastAppliedPitch = -1.0f;
static int   s_lastAppliedRepeatMode = -1;

static std::string Il2CppStrToUtf8(void* strObj) {
    if (!IsValidUserPointer(strObj)) return "";
    int len = *(int*)((char*)strObj + 0x10);
    if (len <= 0 || len > 512) return "";
    const wchar_t* w = (const wchar_t*)((char*)strObj + 0x14);
    int u8Len = WideCharToMultiByte(CP_UTF8, 0, w, len, nullptr, 0, nullptr, nullptr);
    if (u8Len <= 0) return "";
    std::string out((size_t)u8Len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, len, &out[0], u8Len, nullptr, nullptr);
    return out;
}

static std::string GetUnityObjNameSafe(void* obj) {
    if (!obj || !IsUnityObjectAlive(obj) || !s_fn_ObjGetName || !s_mi_Obj_GetName) return "";
    void* strObj = s_fn_ObjGetName(obj, s_mi_Obj_GetName);
    return Il2CppStrToUtf8(strObj);
}

static std::string CleanTrackDisplayName(const std::string& raw) {
    if (raw.empty()) return "Unknown Track";
    std::string s = raw;

    // Remove "(Clone)" if present
    size_t clonePos = s.find("(Clone)");
    if (clonePos != std::string::npos) {
        s = s.substr(0, clonePos);
    }

    // Trim trailing whitespace
    while (!s.empty() && s.back() == ' ') s.pop_back();

    // Strip common engine prefixes
    const char* prefixes[] = { "Music_", "MUS_", "SND_Music_", "Audio_", "Track_" };
    for (const char* p : prefixes) {
        size_t plen = strlen(p);
        if (s.size() > plen && _strnicmp(s.c_str(), p, plen) == 0) {
            s = s.substr(plen);
            break;
        }
    }

    for (char& c : s) {
        if (c == '_') c = ' ';
    }
    return s.empty() ? raw : s;
}

static bool IsTrackFavoriteLocked(const std::string& rawName) {
    return IsMusicFavorite(rawName);
}

static bool EnsureMusicInited() {
    if (s_musicInited) return true;
    if (s_musicInitFailed) return false;

    static DWORD s_lastAttempt = 0;
    DWORD now = GetTickCount();
    if (now - s_lastAttempt < 1000) return false;
    s_lastAttempt = now;

    void* cManagers = FindClass("Assembly-CSharp", "", "Managers");
    void* cHolder   = FindClass("Assembly-CSharp", "", "Holder");
    void* cAM       = FindClass("Assembly-CSharp", "", "AudioManager");
    void* cAE       = FindClass("Assembly-CSharp", "", "AudioEmitter");
    void* cGame     = FindClass("Assembly-CSharp", "", "Game");
    void* cBiome    = FindClass("Assembly-CSharp", "", "BiomeData");
    void* cObj      = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
    void* cAS       = FindClass("UnityEngine.AudioModule", "UnityEngine", "AudioSource");
    if (!cAS) cAS   = FindClass("UnityEngine", "UnityEngine", "AudioSource");
    void* cAC       = FindClass("UnityEngine.AudioModule", "UnityEngine", "AudioClip");
    if (!cAC) cAC   = FindClass("UnityEngine", "UnityEngine", "AudioClip");

    if (!cManagers || !cHolder || !cAM || !cAE || !cObj || !cAS || !cAC) {
        static bool s_loggedOnce = false;
        if (!s_loggedOnce) {
            s_loggedOnce = true;
            Log("MusicPlayer: missing audio classes (AM=%p AE=%p AS=%p AC=%p)", cAM, cAE, cAS, cAC);
        }
        return false;
    }

    s_mi_Managers_get_Inst = FindMethod(cManagers, "get_Inst", 0);
    s_off_mgrHolder        = FieldOffset(cManagers, "holder");
    s_off_mgrAudioMgr      = FieldOffset(cManagers, "audioManager");
    s_off_mgrGame          = FieldOffset(cManagers, "game");
    s_off_holderMusic      = FieldOffset(cHolder, "music");

    s_mi_AM_PlayTrack      = FindMethod(cAM, "PlayTrack", 2);
    s_mi_AM_MuteSound      = FindMethod(cAM, "MuteGameSound", 0);
    s_mi_AM_MuteNone       = FindMethod(cAM, "MuteNone", 0);
    s_mi_AM_SetBlockQueued = FindMethod(cAM, "set_BlockQueuedTracks", 1);
    s_mi_AM_GetBlockQueued = FindMethod(cAM, "get_BlockQueuedTracks", 0);
    s_mi_AM_SetMusicVol    = FindMethod(cAM, "set_musicVolume", 1);
    s_mi_AM_GetMusicVol    = FindMethod(cAM, "get_musicVolume", 0);
    s_mi_AM_SetSoundVol    = FindMethod(cAM, "set_soundVolume", 1);
    s_mi_AM_GetSoundVol    = FindMethod(cAM, "get_soundVolume", 0);
    s_off_amCurrentEmitter = FieldOffset(cAM, "_currentEmitter");
    s_off_amQueuedTrack    = FieldOffset(cAM, "_queuedTrack");
    s_off_amMusicVol       = FieldOffset(cAM, "_musicVolume");
    s_off_amSoundVol       = FieldOffset(cAM, "_soundVolume");

    if (cGame) {
        s_off_gameVictoryMusic  = FieldOffset(cGame, "victoryMusic");
        s_off_gameSailAwayMusic = FieldOffset(cGame, "SailAwayMusic");
    }
    if (cBiome) {
        s_mi_Biome_get_Current = FindMethod(cBiome, "get_Current", 0);
        s_off_biomeIntroSong   = FieldOffset(cBiome, "introSong");
    }

    s_off_aeClips          = FieldOffset(cAE, "clips");
    s_off_aeSource         = FieldOffset(cAE, "source");
    s_mi_AE_Stop           = FindMethod(cAE, "Stop", 0);
    s_mi_AE_GetIsPlaying   = FindMethod(cAE, "get_IsPlaying", 0);
    s_mi_AE_GetDefaultClip = FindMethod(cAE, "get_DefaultClip", 0);

    s_mi_Obj_GetName       = FindMethod(cObj, "get_name", 0);
    s_fn_ObjGetName        = s_mi_Obj_GetName ? (t_ObjGetName)MethodPtr(s_mi_Obj_GetName) : nullptr;

    s_mi_AS_GetIsPlaying   = FindMethod(cAS, "get_isPlaying", 0);
    s_mi_AS_GetTime        = FindMethod(cAS, "get_time", 0);
    s_mi_AS_SetTime        = FindMethod(cAS, "set_time", 1);
    s_mi_AS_SetPitch       = FindMethod(cAS, "set_pitch", 1);
    s_mi_AS_SetLoop        = FindMethod(cAS, "set_loop", 1);
    s_mi_AS_Pause          = FindMethod(cAS, "Pause", 0);
    s_mi_AS_UnPause        = FindMethod(cAS, "UnPause", 0);
    s_mi_AS_Stop           = FindMethod(cAS, "Stop", 0);
    s_mi_AS_GetClip        = FindMethod(cAS, "get_clip", 0);
    s_mi_AC_GetLength      = FindMethod(cAC, "get_length", 0);

    void* cAL = FindClass("UnityEngine.AudioModule", "UnityEngine", "AudioListener");
    if (!cAL) cAL = FindClass("UnityEngine", "UnityEngine", "AudioListener");
    if (cAL) s_mi_AL_GetPause = FindMethod(cAL, "get_pause", 0);

    s_fn_AS_GetIsPlaying   = s_mi_AS_GetIsPlaying   ? (t_BoolGetter)MethodPtr(s_mi_AS_GetIsPlaying)   : nullptr;
    s_fn_AS_GetTime        = s_mi_AS_GetTime        ? (t_FloatGetter)MethodPtr(s_mi_AS_GetTime)        : nullptr;
    s_fn_AS_GetClip        = s_mi_AS_GetClip        ? (t_PtrGetter)MethodPtr(s_mi_AS_GetClip)          : nullptr;
    s_fn_AC_GetLength      = s_mi_AC_GetLength      ? (t_FloatGetter)MethodPtr(s_mi_AC_GetLength)      : nullptr;
    s_fn_AM_GetBlock       = s_mi_AM_GetBlockQueued ? (t_BoolGetter)MethodPtr(s_mi_AM_GetBlockQueued)  : nullptr;
    s_fn_AM_GetMusicVol    = s_mi_AM_GetMusicVol    ? (t_FloatGetter)MethodPtr(s_mi_AM_GetMusicVol)    : nullptr;
    s_fn_AM_GetSoundVol    = s_mi_AM_GetSoundVol    ? (t_FloatGetter)MethodPtr(s_mi_AM_GetSoundVol)    : nullptr;
    s_fn_AE_GetPlaying     = s_mi_AE_GetIsPlaying   ? (t_BoolGetter)MethodPtr(s_mi_AE_GetIsPlaying)    : nullptr;
    s_fn_AE_GetDefClip     = s_mi_AE_GetDefaultClip ? (t_PtrGetter)MethodPtr(s_mi_AE_GetDefaultClip)   : nullptr;

    if (!s_mi_Managers_get_Inst || !s_mi_AM_PlayTrack || !s_off_holderMusic) {
        s_musicInitFailed = true;
        Log("MusicPlayer: failed to resolve essential Music APIs");
        return false;
    }

    srand((unsigned)GetTickCount() ^ (unsigned)time(nullptr));
    s_musicInited = true;
    LogVerbose("MUSIC", "MusicPlayer initialized cleanly");
    return true;
}

static void GetManagerPtrs(void*& outMgr, void*& outHolder, void*& outAM, void*& outGame) {
    outMgr = outHolder = outAM = outGame = nullptr;
    if (!EnsureMusicInited()) return;
    void* exc = nullptr;
    outMgr = il2cpp_runtime_invoke(s_mi_Managers_get_Inst, nullptr, nullptr, &exc);
    if (exc || !IsValidUserPointer(outMgr)) { outMgr = nullptr; return; }
    outHolder = s_off_mgrHolder   ? GetField<void*>(outMgr, s_off_mgrHolder)   : nullptr;
    outAM     = s_off_mgrAudioMgr ? GetField<void*>(outMgr, s_off_mgrAudioMgr) : nullptr;
    outGame   = s_off_mgrGame     ? GetField<void*>(outMgr, s_off_mgrGame)     : nullptr;
    if (!IsUnityObjectAlive(outHolder)) outHolder = nullptr;
    if (!IsUnityObjectAlive(outAM))     outAM = nullptr;
    if (!IsUnityObjectAlive(outGame))   outGame = nullptr;
}

static void InvokeVoid0(void* method, void* obj) {
    if (!method || !obj || !IsUnityObjectAlive(obj)) return;
    void* exc = nullptr;
    il2cpp_runtime_invoke(method, obj, nullptr, &exc);
}

static void InvokeBool1(void* method, void* obj, bool val) {
    if (!method || !obj || !IsUnityObjectAlive(obj)) return;
    void* args[1] = { &val };
    void* exc = nullptr;
    il2cpp_runtime_invoke(method, obj, args, &exc);
}

static void InvokeFloat1(void* method, void* obj, float val) {
    if (!method || !obj || !IsUnityObjectAlive(obj)) return;
    void* args[1] = { &val };
    void* exc = nullptr;
    il2cpp_runtime_invoke(method, obj, args, &exc);
}

static void* GetEmitterDefaultClipSafe(void* emitter) {
    if (!emitter || !IsUnityObjectAlive(emitter)) return nullptr;
    if (s_fn_AE_GetDefClip && s_mi_AE_GetDefaultClip) {
        return s_fn_AE_GetDefClip(emitter, s_mi_AE_GetDefaultClip);
    }
    if (s_off_aeClips) {
        void* arr = GetField<void*>(emitter, s_off_aeClips);
        if (IsValidUserPointer(arr) && il2cpp_array_length && il2cpp_array_length(arr) > 0) {
            return *(void**)((char*)arr + 0x20);
        }
    }
    return nullptr;
}

static float GetClipLengthSafe(void* clip) {
    if (!clip || !IsUnityObjectAlive(clip) || !s_fn_AC_GetLength || !s_mi_AC_GetLength) return 0.0f;
    float len = s_fn_AC_GetLength(clip, s_mi_AC_GetLength);
    if (len < 0.0f || len > 36000.0f || std::isnan(len)) return 0.0f;
    return len;
}

static void AddTrackToLibrary(std::vector<InternalTrack>& list,
                                std::unordered_set<void*>& seenPtrs,
                                std::unordered_set<std::string>& seenNames,
                                void* emitter,
                                const char* category,
                                const char* fallbackName = nullptr) {
    if (!emitter || !IsUnityObjectAlive(emitter)) return;
    if (seenPtrs.count(emitter)) return;

    std::string raw = GetUnityObjNameSafe(emitter);
    if (raw.empty() && fallbackName) raw = fallbackName;
    if (raw.empty()) return;
    if (seenNames.count(raw)) return;

    seenPtrs.insert(emitter);
    seenNames.insert(raw);

    InternalTrack tr;
    tr.rawName = raw;
    tr.displayName = CleanTrackDisplayName(raw);
    tr.category = category ? category : "Soundtrack";
    tr.emitter = emitter;
    tr.defaultClip = GetEmitterDefaultClipSafe(emitter);
    tr.durationSec = GetClipLengthSafe(tr.defaultClip);
    list.push_back(std::move(tr));
}

static void RefreshLibraryMainThread() {
    void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
    GetManagerPtrs(mgr, holder, am, game);
    if (!holder) return;

    std::vector<InternalTrack> next;
    std::unordered_set<void*> seenPtrs;
    std::unordered_set<std::string> seenNames;

    void* listObj = GetField<void*>(holder, s_off_holderMusic);
    if (IsValidUserPointer(listObj)) {
        void* itemsArr = *(void**)((char*)listObj + 0x10);
        int sz = *(int*)((char*)listObj + 0x18);
        if (IsValidUserPointer(itemsArr) && sz > 0 && sz < 1024) {
            void** items = (void**)((char*)itemsArr + 0x20);
            next.reserve((size_t)sz + 4);
            for (int i = 0; i < sz; i++) {
                AddTrackToLibrary(next, seenPtrs, seenNames, items[i], "Soundtrack");
            }
        }
    }

    if (game) {
        if (s_off_gameVictoryMusic) {
            AddTrackToLibrary(next, seenPtrs, seenNames, GetField<void*>(game, s_off_gameVictoryMusic), "Special", "Victory Music");
        }
        if (s_off_gameSailAwayMusic) {
            AddTrackToLibrary(next, seenPtrs, seenNames, GetField<void*>(game, s_off_gameSailAwayMusic), "Special", "Sail Away Music");
        }
    }

    if (s_mi_Biome_get_Current && s_off_biomeIntroSong) {
        void* exc = nullptr;
        void* biome = il2cpp_runtime_invoke(s_mi_Biome_get_Current, nullptr, nullptr, &exc);
        if (!exc && biome && IsUnityObjectAlive(biome)) {
            AddTrackToLibrary(next, seenPtrs, seenNames, GetField<void*>(biome, s_off_biomeIntroSong), "Special", "Biome Intro");
        }
    }

    s_library = std::move(next);
    s_lastHolder = holder;
    LogVerbose("MUSIC", "Refreshed soundtrack library: %zu tracks", s_library.size());
}

static int MatchLibraryIndex(void* emitter, const std::string& rawNameHint) {
    if (s_library.empty()) return -1;

    void* targetClip = GetEmitterDefaultClipSafe(emitter);
    if (targetClip) {
        for (int i = 0; i < (int)s_library.size(); i++) {
            if (s_library[i].defaultClip == targetClip) return i;
        }
    }

    std::string cleanHint = rawNameHint;
    size_t clonePos = cleanHint.find("(Clone)");
    if (clonePos != std::string::npos) cleanHint = cleanHint.substr(0, clonePos);

    if (!cleanHint.empty()) {
        for (int i = 0; i < (int)s_library.size(); i++) {
            if (s_library[i].rawName == cleanHint) return i;
        }
    }
    return -1;
}

static void SyncDirectorBlockState(void* am) {
    if (!am || !s_mi_AM_SetBlockQueued) return;
    bool shouldBlock = g_config.musicBlockDirector || (g_config.musicRepeatMode != 0);
    InvokeBool1(s_mi_AM_SetBlockQueued, am, shouldBlock);
}

static std::vector<int> BuildActivePlaylistIndices() {
    std::vector<int> pool;
    if (s_library.empty()) return pool;
    if (g_config.musicFavoritesOnly) {
        for (int i = 0; i < (int)s_library.size(); i++) {
            if (IsTrackFavoriteLocked(s_library[i].rawName)) pool.push_back(i);
        }
    }
    if (pool.empty()) {
        pool.reserve(s_library.size());
        for (int i = 0; i < (int)s_library.size(); i++) pool.push_back(i);
    }
    return pool;
}

static bool IsGameAudioPaused() {
    if (!IsGamePlaying()) return true;
    if (s_mi_AL_GetPause) {
        typedef bool (*t_GetPause)(const void*);
        void* fn = MethodPtr(s_mi_AL_GetPause);
        if (fn && ((t_GetPause)fn)(s_mi_AL_GetPause)) return true;
    }
    return false;
}

static void DoPlayIndex(int idx, bool isAutoRepeatSame = false) {
    void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
    GetManagerPtrs(mgr, holder, am, game);
    if (!am) return;
    if (s_library.empty() || s_lastHolder != holder) RefreshLibraryMainThread();
    if (idx < 0 || idx >= (int)s_library.size()) return;

    void* trackPrefab = s_library[idx].emitter;
    if (!trackPrefab || !IsUnityObjectAlive(trackPrefab)) {
        RefreshLibraryMainThread();
        if (idx >= (int)s_library.size()) return;
        trackPrefab = s_library[idx].emitter;
        if (!trackPrefab || !IsUnityObjectAlive(trackPrefab)) return;
    }

    // Stop any paused emitter first so we don't leak or double-play
    if (s_pausedEmitter && IsUnityObjectAlive(s_pausedEmitter)) {
        InvokeVoid0(s_mi_AE_Stop, s_pausedEmitter);
    }
    s_pausedEmitter = nullptr;
    s_pausedSource = nullptr;
    s_userPaused = false;
    s_userStopped = false;

    // Clear queued track so Director doesn't immediately overwrite
    if (s_off_amQueuedTrack) {
        SetField<void*>(am, s_off_amQueuedTrack, nullptr);
    }

    // AudioManager.PlayTrack ignores same DefaultClip if _currentEmitter is set; clear if needed
    void* curEm = s_off_amCurrentEmitter ? GetField<void*>(am, s_off_amCurrentEmitter) : nullptr;
    if (curEm && IsUnityObjectAlive(curEm)) {
        void* curClip = GetEmitterDefaultClipSafe(curEm);
        if (curClip == s_library[idx].defaultClip || g_config.musicFadeDuration <= 0.05f) {
            InvokeVoid0(s_mi_AE_Stop, curEm);
            SetField<void*>(am, s_off_amCurrentEmitter, nullptr);
        }
    } else if (curEm && s_off_amCurrentEmitter) {
        SetField<void*>(am, s_off_amCurrentEmitter, nullptr);
    }

    float fadeIn = g_config.musicFadeDuration;
    if (fadeIn < 0.0f) fadeIn = 0.0f;
    if (fadeIn > 3.0f) fadeIn = 3.0f;

    void* args[2] = { trackPrefab, &fadeIn };
    void* exc = nullptr;
    il2cpp_runtime_invoke(s_mi_AM_PlayTrack, am, args, &exc);

    s_lastRequestedIdx = idx;
    SyncDirectorBlockState(am);

    void* newEm = s_off_amCurrentEmitter ? GetField<void*>(am, s_off_amCurrentEmitter) : nullptr;
    if (newEm && IsUnityObjectAlive(newEm)) {
        s_activeEmitter = newEm;
        s_lastToastEmitter = newEm;
        void* src = s_off_aeSource ? GetField<void*>(newEm, s_off_aeSource) : nullptr;
        if (src && IsUnityObjectAlive(src)) {
            s_activeSource = src;
            InvokeFloat1(s_mi_AS_SetTime, src, 0.0f); // Always start newly played / repeated tracks at 00:00
            InvokeFloat1(s_mi_AS_SetPitch, src, g_config.musicPitch);
            if (g_config.musicRepeatMode != 0) {
                InvokeBool1(s_mi_AS_SetLoop, src, false); // Let track end naturally so Repeat One restarts from 00:00
            }
            s_lastAppliedSource = src;
            s_lastAppliedPitch = g_config.musicPitch;
            s_lastAppliedRepeatMode = g_config.musicRepeatMode;
        }
        s_wasPlaying = true;
    }

    LogVerbose("MUSIC", "Playing [%d] %s (pitch=%.2fx, repeat=%d)", idx, s_library[idx].displayName.c_str(), g_config.musicPitch, g_config.musicRepeatMode);
    if (g_config.musicShowToasts && !isAutoRepeatSame) {
        AddToast(TR_RAW("TOAST_MUSIC_TAG"), LogType::Action, TR_RAW("TOAST_MUSIC_PLAYING_FMT"), s_library[idx].displayName.c_str());
    }
}

static int PickNextIndex(int direction) {
    std::vector<int> pool = BuildActivePlaylistIndices();
    if (pool.empty()) return -1;
    if (pool.size() == 1) return pool[0];

    int cur = s_lastRequestedIdx;
    if (g_config.musicRepeatMode == 3) { // Shuffle
        int pick = cur;
        for (int tries = 0; tries < 8 && pick == cur; tries++) {
            pick = pool[(size_t)(rand() % pool.size())];
        }
        return pick;
    }

    auto it = std::find(pool.begin(), pool.end(), cur);
    if (it == pool.end()) {
        return (direction >= 0) ? pool.front() : pool.back();
    }
    int pos = (int)(it - pool.begin());
    int n = (int)pool.size();
    int nextPos = (pos + direction + n) % n;
    return pool[(size_t)nextPos];
}

static void PublishSnapshot(const MusicSnapshot& snap) {
    AcquireSRWLockExclusive(&s_musicLock);
    s_snapshot = snap;
    ReleaseSRWLockExclusive(&s_musicLock);
}

} // namespace

void UpdateMusicPlayer() {
    if (g_isExiting) return;

    bool ranActions = DrainMusicActions();
    DWORD now = GetTickCount();
    DWORD interval = (g_menuVisible && GetActiveTab() == TAB_IDX_MUSIC) ? 140 : 350;
    if (!ranActions && now - s_lastTickMs < interval) return;
    s_lastTickMs = now;

    void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
    GetManagerPtrs(mgr, holder, am, game);
    if (!holder || !am) {
        if (s_lastHolder || s_lastAudioMgr || !s_library.empty()) {
            ResetMusicPlayerOnMenu();
        } else {
            MusicSnapshot emptySnap;
            emptySnap.pitch = g_config.musicPitch;
            emptySnap.sfxMuted = g_config.musicOnlyMuteSfx;
            emptySnap.directorBlocked = g_config.musicBlockDirector;
            PublishSnapshot(emptySnap);
        }
        return;
    }

    if (holder != s_lastHolder || s_library.empty()) {
        s_activeEmitter = nullptr;
        s_activeSource = nullptr;
        s_pausedEmitter = nullptr;
        s_pausedSource = nullptr;
        s_userPaused = false;
        s_userStopped = false;
        s_wasPlaying = false;
        RefreshLibraryMainThread();
    }

    // Apply persistent SFX-mute mode cleanly whenever AudioManager instance changes
    if (am != s_lastAudioMgr) {
        s_lastAudioMgr = am;
        if (g_config.musicOnlyMuteSfx && s_mi_AM_MuteSound) {
            InvokeVoid0(s_mi_AM_MuteSound, am);
        }
        if (g_config.musicBlockDirector || g_config.musicRepeatMode != 0) {
            SyncDirectorBlockState(am);
        }
    }

    void* curEmitter = s_off_amCurrentEmitter ? GetField<void*>(am, s_off_amCurrentEmitter) : nullptr;
    if (!IsUnityObjectAlive(curEmitter)) curEmitter = nullptr;

    // If user paused, Unity's AudioManager.Update() sets _currentEmitter to null; keep our tracked paused source!
    if (s_userPaused && curEmitter == nullptr && s_pausedEmitter && IsUnityObjectAlive(s_pausedEmitter)) {
        curEmitter = s_pausedEmitter;
    } else if (curEmitter != nullptr && s_userPaused && curEmitter != s_pausedEmitter) {
        // Another track started externally while paused -> stop orphaned paused emitter & cancel pause state
        if (s_pausedEmitter && IsUnityObjectAlive(s_pausedEmitter)) {
            InvokeVoid0(s_mi_AE_Stop, s_pausedEmitter);
        }
        s_userPaused = false;
        s_pausedEmitter = nullptr;
        s_pausedSource = nullptr;
    }

    void* curSource = nullptr;
    if (curEmitter && s_off_aeSource) {
        curSource = GetField<void*>(curEmitter, s_off_aeSource);
        if (!IsUnityObjectAlive(curSource)) curSource = nullptr;
    }

    bool gameAudioPaused = IsGameAudioPaused();
    bool sourcePlaying = false;
    float curTime = 0.0f;
    float totalLen = 0.0f;
    if (curSource) {
        if (s_fn_AS_GetIsPlaying && s_mi_AS_GetIsPlaying) {
            sourcePlaying = s_fn_AS_GetIsPlaying(curSource, s_mi_AS_GetIsPlaying);
        }
        if (s_fn_AS_GetTime && s_mi_AS_GetTime) {
            curTime = s_fn_AS_GetTime(curSource, s_mi_AS_GetTime);
            if (curTime < 0.0f || std::isnan(curTime)) curTime = 0.0f;
        }
        if (s_fn_AS_GetClip && s_mi_AS_GetClip) {
            void* activeClip = s_fn_AS_GetClip(curSource, s_mi_AS_GetClip);
            totalLen = GetClipLengthSafe(activeClip);
        }

        // Apply pitch / loop state only when source or setting changes (never enable native loop for Repeat One)
        if (sourcePlaying || s_userPaused || gameAudioPaused) {
            bool srcChanged = (curSource != s_lastAppliedSource);
            if (srcChanged || fabsf(g_config.musicPitch - s_lastAppliedPitch) > 0.001f) {
                InvokeFloat1(s_mi_AS_SetPitch, curSource, g_config.musicPitch);
                s_lastAppliedPitch = g_config.musicPitch;
            }
            if (g_config.musicRepeatMode != 0 && (srcChanged || g_config.musicRepeatMode != s_lastAppliedRepeatMode)) {
                InvokeBool1(s_mi_AS_SetLoop, curSource, false);
                s_lastAppliedRepeatMode = g_config.musicRepeatMode;
            }
            s_lastAppliedSource = curSource;
        }
    }

    bool actuallyActive = !gameAudioPaused && (sourcePlaying || (curEmitter && s_fn_AE_GetPlaying && s_mi_AE_GetIsPlaying && s_fn_AE_GetPlaying(curEmitter, s_mi_AE_GetIsPlaying)));
    if (curEmitter) {
        s_activeEmitter = curEmitter;
        s_activeSource = curSource;
    }

    std::string rawCurName = curEmitter ? GetUnityObjNameSafe(curEmitter) : "";
    int matchedIdx = curEmitter ? MatchLibraryIndex(curEmitter, rawCurName) : -1;
    if (matchedIdx >= 0) {
        s_lastRequestedIdx = matchedIdx;
        if (totalLen <= 0.0f) totalLen = s_library[matchedIdx].durationSec;
    }

    // Track natural song completion for Repeat / Continuous Radio / Shuffle
    // Skip auto-advance while AudioListener / game is paused so ESC pause menu never spams restarts!
    if (actuallyActive) {
        s_wasPlaying = true;
        s_userStopped = false;
        if (curEmitter != s_lastToastEmitter) {
            s_lastToastEmitter = curEmitter;
            if (g_config.musicShowToasts && matchedIdx >= 0) {
                AddToast(TR_RAW("TOAST_MUSIC_TAG"), LogType::Info, TR_RAW("TOAST_MUSIC_PLAYING_FMT"),
                         s_library[matchedIdx].displayName.c_str());
            }
        }
    } else if (!gameAudioPaused && s_wasPlaying && !s_userPaused && !s_userStopped) {
        if (now - s_lastAutoAdvanceMs >= 1000) {
            s_wasPlaying = false;
            s_lastAutoAdvanceMs = now;
            if (g_config.musicRepeatMode == 1 && s_lastRequestedIdx >= 0) {
                DoPlayIndex(s_lastRequestedIdx, true);
            } else if (g_config.musicRepeatMode == 2 || g_config.musicRepeatMode == 3) {
                int nextIdx = PickNextIndex(+1);
                if (nextIdx >= 0) DoPlayIndex(nextIdx, nextIdx == s_lastRequestedIdx);
            }
        }
    }

    MusicSnapshot snap;
    snap.ready = true;
    snap.isPlaying = actuallyActive && !s_userPaused;
    snap.isPaused = s_userPaused || (gameAudioPaused && curEmitter != nullptr && !s_userStopped);
    snap.directorBlocked = (s_fn_AM_GetBlock && s_mi_AM_GetBlockQueued) ? s_fn_AM_GetBlock(am, s_mi_AM_GetBlockQueued) : g_config.musicBlockDirector;
    snap.sfxMuted = g_config.musicOnlyMuteSfx;
    snap.currentIndex = (matchedIdx >= 0) ? matchedIdx : (s_userPaused ? s_lastRequestedIdx : -1);
    if (snap.currentIndex >= 0 && snap.currentIndex < (int)s_library.size()) {
        snap.currentTrackName = s_library[snap.currentIndex].displayName;
    } else if (!rawCurName.empty()) {
        snap.currentTrackName = CleanTrackDisplayName(rawCurName);
    }
    snap.currentTime = curTime;
    snap.totalLength = totalLen;
    snap.pitch = g_config.musicPitch;
    float mVol = (s_fn_AM_GetMusicVol && s_mi_AM_GetMusicVol) ? s_fn_AM_GetMusicVol(am, s_mi_AM_GetMusicVol)
               : (s_off_amMusicVol ? GetField<float>(am, s_off_amMusicVol) : 0.5f);
    float sVol = (s_fn_AM_GetSoundVol && s_mi_AM_GetSoundVol) ? s_fn_AM_GetSoundVol(am, s_mi_AM_GetSoundVol)
               : (s_off_amSoundVol ? GetField<float>(am, s_off_amSoundVol) : 1.0f);
    if (std::isnan(mVol) || mVol < 0.0f || mVol > 1.0f) {
        mVol = s_off_amMusicVol ? GetField<float>(am, s_off_amMusicVol) : 0.5f;
    }
    if (std::isnan(sVol) || sVol < 0.0f || sVol > 1.0f) {
        sVol = s_off_amSoundVol ? GetField<float>(am, s_off_amSoundVol) : 1.0f;
    }
    snap.musicVolume = std::max(0.0f, std::min(1.0f, std::isnan(mVol) ? 0.5f : mVol));
    snap.sfxVolume   = std::max(0.0f, std::min(1.0f, std::isnan(sVol) ? 1.0f : sVol));

    bool rebuildTracks = (g_menuVisible && GetActiveTab() == TAB_IDX_MUSIC) || ranActions;
    if (!rebuildTracks) {
        AcquireSRWLockShared(&s_musicLock);
        rebuildTracks = (s_snapshot.tracks.size() != s_library.size());
        ReleaseSRWLockShared(&s_musicLock);
    }

    if (rebuildTracks) {
        snap.tracks.reserve(s_library.size());
        for (int i = 0; i < (int)s_library.size(); i++) {
            MusicTrackInfo ti;
            ti.index = i;
            ti.rawName = s_library[i].rawName;
            ti.displayName = s_library[i].displayName;
            ti.category = s_library[i].category;
            ti.durationSec = s_library[i].durationSec;
            ti.isFavorite = IsTrackFavoriteLocked(s_library[i].rawName);
            snap.tracks.push_back(std::move(ti));
        }
        PublishSnapshot(snap);
    } else {
        AcquireSRWLockExclusive(&s_musicLock);
        snap.tracks = std::move(s_snapshot.tracks);
        s_snapshot = std::move(snap);
        ReleaseSRWLockExclusive(&s_musicLock);
    }
}

MusicSnapshot GetMusicSnapshot() {
    AcquireSRWLockShared(&s_musicLock);
    MusicSnapshot copy = s_snapshot;
    ReleaseSRWLockShared(&s_musicLock);
    return copy;
}

void MusicPlayIndex(int index) {
    QueueMusicAction([index]() {
        DoPlayIndex(index);
    });
}

void MusicTogglePause() {
    QueueMusicAction([]() {
        void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
        GetManagerPtrs(mgr, holder, am, game);
        if (!am) return;

        if (s_userPaused) {
            if (s_pausedSource && IsUnityObjectAlive(s_pausedSource) && s_pausedEmitter && IsUnityObjectAlive(s_pausedEmitter)) {
                if (s_off_amCurrentEmitter) SetField<void*>(am, s_off_amCurrentEmitter, s_pausedEmitter);
                InvokeVoid0(s_mi_AS_UnPause, s_pausedSource);
                InvokeFloat1(s_mi_AS_SetPitch, s_pausedSource, g_config.musicPitch);
                if (g_config.musicRepeatMode != 0) {
                    InvokeBool1(s_mi_AS_SetLoop, s_pausedSource, false);
                }
                s_lastAppliedSource = s_pausedSource;
                s_lastAppliedPitch = g_config.musicPitch;
                s_lastAppliedRepeatMode = g_config.musicRepeatMode;
                s_userPaused = false;
                s_userStopped = false;
                s_wasPlaying = true;
                s_pausedEmitter = nullptr;
                s_pausedSource = nullptr;
                LogVerbose("MUSIC", "Resumed paused track");
            } else {
                s_userPaused = false;
                s_pausedEmitter = nullptr;
                s_pausedSource = nullptr;
                if (s_library.empty()) RefreshLibraryMainThread();
                int resumeIdx = (s_lastRequestedIdx >= 0) ? s_lastRequestedIdx : PickNextIndex(+1);
                if (resumeIdx >= 0) DoPlayIndex(resumeIdx);
            }
            return;
        }

        void* curEm = s_off_amCurrentEmitter ? GetField<void*>(am, s_off_amCurrentEmitter) : nullptr;
        if (IsUnityObjectAlive(curEm)) {
            void* src = s_off_aeSource ? GetField<void*>(curEm, s_off_aeSource) : nullptr;
            if (IsUnityObjectAlive(src)) {
                s_pausedEmitter = curEm;
                s_pausedSource = src;
                s_userPaused = true;
                InvokeVoid0(s_mi_AS_Pause, src);
                LogVerbose("MUSIC", "Paused active track");
                return;
            }
        }

        // Nothing currently playing: start last requested or first active track
        if (s_library.empty()) RefreshLibraryMainThread();
        int startIdx = (s_lastRequestedIdx >= 0) ? s_lastRequestedIdx : PickNextIndex(+1);
        if (startIdx >= 0) DoPlayIndex(startIdx);
    });
}

void MusicStop() {
    QueueMusicAction([]() {
        void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
        GetManagerPtrs(mgr, holder, am, game);
        if (!am) return;

        s_userStopped = true;
        s_userPaused = false;
        s_wasPlaying = false;

        if (s_pausedSource && IsUnityObjectAlive(s_pausedSource)) {
            InvokeVoid0(s_mi_AS_Stop, s_pausedSource);
        }
        if (s_pausedEmitter && IsUnityObjectAlive(s_pausedEmitter)) {
            InvokeVoid0(s_mi_AE_Stop, s_pausedEmitter);
        }
        s_pausedEmitter = nullptr;
        s_pausedSource = nullptr;

        void* curEm = s_off_amCurrentEmitter ? GetField<void*>(am, s_off_amCurrentEmitter) : nullptr;
        if (IsUnityObjectAlive(curEm)) {
            InvokeVoid0(s_mi_AE_Stop, curEm);
            if (s_off_amCurrentEmitter) SetField<void*>(am, s_off_amCurrentEmitter, nullptr);
        }
        if (s_off_amQueuedTrack) SetField<void*>(am, s_off_amQueuedTrack, nullptr);
        s_activeEmitter = nullptr;
        s_activeSource = nullptr;
        LogVerbose("MUSIC", "Playback stopped");
    });
}

void MusicNext() {
    QueueMusicAction([]() {
        if (s_library.empty()) RefreshLibraryMainThread();
        int idx = PickNextIndex(+1);
        if (idx >= 0) DoPlayIndex(idx);
    });
}

void MusicPrev() {
    QueueMusicAction([]() {
        if (s_library.empty()) RefreshLibraryMainThread();
        // If > 4s into song, restart current song first; otherwise go previous
        void* src = s_userPaused ? s_pausedSource : s_activeSource;
        if (src && IsUnityObjectAlive(src) && s_fn_AS_GetTime && s_mi_AS_GetTime && s_lastRequestedIdx >= 0) {
            float t = s_fn_AS_GetTime(src, s_mi_AS_GetTime);
            if (t > 4.0f) {
                DoPlayIndex(s_lastRequestedIdx);
                return;
            }
        }
        int idx = PickNextIndex(-1);
        if (idx >= 0) DoPlayIndex(idx);
    });
}

void MusicSeek(float seconds) {
    QueueMusicAction([seconds]() {
        void* src = s_userPaused ? s_pausedSource : s_activeSource;
        if (!src || !IsUnityObjectAlive(src) || !s_mi_AS_SetTime) return;
        float maxT = 0.0f;
        if (s_fn_AS_GetClip && s_mi_AS_GetClip) {
            maxT = GetClipLengthSafe(s_fn_AS_GetClip(src, s_mi_AS_GetClip));
        }
        float clamped = std::max(0.0f, seconds);
        if (maxT > 0.1f && clamped >= maxT - 0.05f) clamped = maxT - 0.05f;
        InvokeFloat1(s_mi_AS_SetTime, src, clamped);
    });
}

void MusicSetPitch(float pitch) {
    if (pitch < 0.5f) pitch = 0.5f;
    if (pitch > 2.0f) pitch = 2.0f;
    g_config.musicPitch = pitch;
    QueueMusicAction([pitch]() {
        void* src = s_userPaused ? s_pausedSource : s_activeSource;
        if (src && IsUnityObjectAlive(src)) {
            InvokeFloat1(s_mi_AS_SetPitch, src, pitch);
        }
    });
}

void MusicSetRepeatMode(int mode) {
    if (mode < 0 || mode > 3) mode = 0;
    g_config.musicRepeatMode = mode;
    QueueMusicAction([mode]() {
        void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
        GetManagerPtrs(mgr, holder, am, game);
        if (am) SyncDirectorBlockState(am);
        void* src = s_userPaused ? s_pausedSource : s_activeSource;
        if (src && IsUnityObjectAlive(src)) {
            InvokeBool1(s_mi_AS_SetLoop, src, false);
            s_lastAppliedRepeatMode = mode;
        }
    });
}

void MusicSetBlockDirector(bool block) {
    g_config.musicBlockDirector = block;
    QueueMusicAction([]() {
        void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
        GetManagerPtrs(mgr, holder, am, game);
        if (am) SyncDirectorBlockState(am);
    });
}

void MusicSetVolumes(float musicVol, float sfxVol) {
    if (musicVol < 0.0f) musicVol = 0.0f;
    if (musicVol > 1.0f) musicVol = 1.0f;
    if (sfxVol < 0.0f) sfxVol = 0.0f;
    if (sfxVol > 1.0f) sfxVol = 1.0f;
    QueueMusicAction([musicVol, sfxVol]() {
        void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
        GetManagerPtrs(mgr, holder, am, game);
        if (!am) return;
        if (s_mi_AM_SetMusicVol) InvokeFloat1(s_mi_AM_SetMusicVol, am, musicVol);
        if (s_mi_AM_SetSoundVol) InvokeFloat1(s_mi_AM_SetSoundVol, am, sfxVol);
    });
}

void MusicSetOnlyMode(bool muteSfx) {
    g_config.musicOnlyMuteSfx = muteSfx;
    QueueMusicAction([muteSfx]() {
        void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
        GetManagerPtrs(mgr, holder, am, game);
        if (!am) return;
        if (muteSfx) InvokeVoid0(s_mi_AM_MuteSound, am);
        else         InvokeVoid0(s_mi_AM_MuteNone, am);
    });
}

void MusicToggleFavorite(const std::string& rawName) {
    if (rawName.empty()) return;
    size_t totalFavs = 0;
    bool nowFav = ToggleMusicFavorite(rawName, &totalFavs);

    AcquireSRWLockExclusive(&s_musicLock);
    for (auto& tr : s_snapshot.tracks) {
        if (tr.rawName == rawName) tr.isFavorite = nowFav;
    }
    ReleaseSRWLockExclusive(&s_musicLock);

    SaveConfig();
    LogVerbose("MUSIC", "Toggled favorite '%s' -> %d (total=%zu)", rawName.c_str(), nowFav ? 1 : 0, totalFavs);
}

void MusicRefreshLibrary() {
    QueueMusicAction([]() {
        RefreshLibraryMainThread();
    });
}

void ResetMusicPlayerOnMenu() {
    s_library.clear();
    s_lastHolder = nullptr;
    s_lastAudioMgr = nullptr;
    s_activeEmitter = nullptr;
    s_activeSource = nullptr;
    s_pausedEmitter = nullptr;
    s_pausedSource = nullptr;
    s_lastToastEmitter = nullptr;
    s_lastAppliedSource = nullptr;
    s_lastAppliedPitch = -1.0f;
    s_lastAppliedRepeatMode = -1;
    s_lastRequestedIdx = -1;
    s_userPaused = false;
    s_userStopped = false;
    s_wasPlaying = false;

    MusicSnapshot emptySnap;
    emptySnap.pitch = g_config.musicPitch;
    emptySnap.sfxMuted = g_config.musicOnlyMuteSfx;
    emptySnap.directorBlocked = g_config.musicBlockDirector;
    PublishSnapshot(emptySnap);
}

void SyncMusicSettingsOnMainThread() {
    QueueMusicAction([]() {
        void* mgr = nullptr; void* holder = nullptr; void* am = nullptr; void* game = nullptr;
        GetManagerPtrs(mgr, holder, am, game);
        if (!am) return;
        SyncDirectorBlockState(am);
        if (g_config.musicOnlyMuteSfx) InvokeVoid0(s_mi_AM_MuteSound, am);
        else                           InvokeVoid0(s_mi_AM_MuteNone, am);
        void* src = s_userPaused ? s_pausedSource : s_activeSource;
        if (src && IsUnityObjectAlive(src)) {
            InvokeFloat1(s_mi_AS_SetPitch, src, g_config.musicPitch);
            if (g_config.musicRepeatMode != 0) {
                InvokeBool1(s_mi_AS_SetLoop, src, false);
            }
            s_lastAppliedSource = src;
            s_lastAppliedPitch = g_config.musicPitch;
            s_lastAppliedRepeatMode = g_config.musicRepeatMode;
        }
    });
}
