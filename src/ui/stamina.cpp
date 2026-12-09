#include "stamina.h"
#include <atomic>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include "il2cpp.h"
#include "cheats.h"
#include "config.h"
#include "fonts.h"
#include "i18n.h"

extern std::atomic<float> g_overlayDisplayHeight;

struct StaminaView {
    float stamina = 1.0f;
    bool  tired = false;
    float tiredTimer = 0.0f;
    float wellFed = 0.0f;
    float screenX = 0.0f;
    float screenY = 0.0f;
    float baseWidth = 60.0f;
    float baseHeight = 14.0f;
    bool  hasScreenPos = false;
};

static StaminaView g_stam[2];
static SRWLOCK     g_stamLock = SRWLOCK_INIT;

static size_t off_playerSteed = 0;
static void*  mi_player_get_steed = nullptr;

static size_t off_steedStamina = 0;
static void*  mi_steed_get_Stamina = nullptr;

static size_t off_steedTired = 0;
static void*  mi_steed_get_IsTired = nullptr;

static size_t off_steedWellFed = 0;
static void*  mi_steed_get_WellFedTimer = nullptr;

static size_t off_steedMover = 0;
static void*  mi_steed_get_mover = nullptr;

static size_t off_steedRunStaminaRate = 0;
static void*  mi_steed_get_runStaminaRate = nullptr;

static size_t off_steedRunSpeed = 0;
static void*  mi_steed_get_runSpeed = nullptr;

static void*  mi_Time_get_time = nullptr;

void CycleStaminaBarStyle() {
    g_config.staminaStyle = (g_config.staminaStyle + 1) % 4;
    SaveConfig();
}

void CycleStaminaBarPosition() {
    g_config.staminaPosMode = (g_config.staminaPosMode + 1) % 4;
    SaveConfig();
}

static const char* GetStaminaStyleKey() {
    switch (g_config.staminaStyle) {
        case 0: return "STAM_STYLE_MINIMAL";
        case 1: return "STAM_STYLE_RPG";
        case 2: return "STAM_STYLE_RETRO";
        case 3: return "STAM_STYLE_DUAL";
        default: return "STAM_STYLE_MINIMAL";
    }
}

static const char* GetStaminaPositionKey() {
    switch (g_config.staminaPosMode) {
        case 0: return "STAM_POS_UNDER";
        case 1: return "STAM_POS_BOTTOM";
        case 2: return "STAM_POS_TOPLEFT";
        case 3: return "STAM_POS_TOPRIGHT";
        default: return "STAM_POS_UNDER";
    }
}

const char* GetStaminaStyleName() {
    return TR(GetStaminaStyleKey());
}

const char* GetStaminaPositionName() {
    return TR(GetStaminaPositionKey());
}

const char* GetStaminaStyleRawName() {
    return TR_RAW(GetStaminaStyleKey());
}

const char* GetStaminaPositionRawName() {
    return TR_RAW(GetStaminaPositionKey());
}

static void* GetGameCamera() {
    static void* s_cMgr = nullptr;
    static void* s_mi_get_Inst = nullptr;
    static void* s_mi_get_game = nullptr;
    static size_t s_off_game = 0;
    static void* s_mi_get_mainCam = nullptr;
    static size_t s_off_mainCam = 0;
    static bool s_camInited = false;
    if (!s_camInited) {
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
            s_mi_get_mainCam = FindMethod(cGame, "get_mainCameraComponent", 0);
            s_off_mainCam = FieldOffset(cGame, "_mainCameraComponent");
            if (!s_off_mainCam) s_off_mainCam = FieldOffset(cGame, "<mainCameraComponent>k__BackingField");
            if (!s_off_mainCam) s_off_mainCam = FieldOffset(cGame, "mainCamera");
        }
        s_camInited = true;
    }
    if (s_mi_get_Inst) {
        typedef void* (*t_get_Inst)(const void*);
        void* mgr = ((t_get_Inst)MethodPtr(s_mi_get_Inst))(s_mi_get_Inst);
        if (mgr) {
            void* game = nullptr;
            if (s_mi_get_game) {
                typedef void* (*t_get_g)(void*, const void*);
                game = ((t_get_g)MethodPtr(s_mi_get_game))(mgr, s_mi_get_game);
            }
            if (!game && s_off_game) {
                game = *(void**)((char*)mgr + s_off_game);
            }
            if (game) {
                if (s_mi_get_mainCam) {
                    typedef void* (*t_get_c)(void*, const void*);
                    void* cam = ((t_get_c)MethodPtr(s_mi_get_mainCam))(game, s_mi_get_mainCam);
                    if (IsUnityObjectAlive(cam)) return cam;
                }
                if (s_off_mainCam) {
                    void* cam = *(void**)((char*)game + s_off_mainCam);
                    if (IsUnityObjectAlive(cam)) return cam;
                }
            }
        }
    }
    if (fn_Camera_get_main && mi_Camera_get_main) {
        void* cam = fn_Camera_get_main(mi_Camera_get_main);
        if (IsUnityObjectAlive(cam)) return cam;
    }
    return nullptr;
}

static void EnsureStaminaInited() {
    EnsureAttached();
    static bool inited = false;
    if (inited) return;

    void* cPlayer = FindClass("Assembly-CSharp", "", "Player");
    if (cPlayer) {
        mi_player_get_steed = FindMethod(cPlayer, "get_steed", 0);
        off_playerSteed = FieldOffset(cPlayer, "_steed");
        if (!off_playerSteed) off_playerSteed = FieldOffset(cPlayer, "<steed>k__BackingField");
        if (!off_playerSteed) off_playerSteed = FieldOffset(cPlayer, "steed");
    }

    void* cSteed = FindClass("Assembly-CSharp", "", "Steed");
    if (cSteed) {
        mi_steed_get_Stamina = FindMethod(cSteed, "get_Stamina", 0);
        off_steedStamina = FieldOffset(cSteed, "<Stamina>k__BackingField");
        if (!off_steedStamina) off_steedStamina = FieldOffset(cSteed, "stamina");
        if (!off_steedStamina) off_steedStamina = FieldOffset(cSteed, "_stamina");

        mi_steed_get_IsTired = FindMethod(cSteed, "get_IsTired", 0);
        off_steedTired   = FieldOffset(cSteed, "_tiredTimer");
        if (!off_steedTired) off_steedTired = FieldOffset(cSteed, "tiredTime");

        mi_steed_get_WellFedTimer = FindMethod(cSteed, "get_WellFedTimer", 0);
        off_steedWellFed = FieldOffset(cSteed, "<WellFedTimer>k__BackingField");
        if (!off_steedWellFed) off_steedWellFed = FieldOffset(cSteed, "_wellFedTimer");
        if (!off_steedWellFed) off_steedWellFed = FieldOffset(cSteed, "wellFedTime");

        mi_steed_get_mover = FindMethod(cSteed, "get_mover", 0);
        off_steedMover = FieldOffset(cSteed, "_mover");
        if (!off_steedMover) off_steedMover = FieldOffset(cSteed, "<mover>k__BackingField");
        if (!off_steedMover) off_steedMover = FieldOffset(cSteed, "mover");

        mi_steed_get_runStaminaRate = FindMethod(cSteed, "get_runStaminaRate", 0);
        off_steedRunStaminaRate = FieldOffset(cSteed, "runStaminaRate");
        if (!off_steedRunStaminaRate) off_steedRunStaminaRate = FieldOffset(cSteed, "_runStaminaRate");

        mi_steed_get_runSpeed = FindMethod(cSteed, "get_runSpeed", 0);
        off_steedRunSpeed = FieldOffset(cSteed, "runSpeed");
        if (!off_steedRunSpeed) off_steedRunSpeed = FieldOffset(cSteed, "_runSpeed");
    }

    void* cTime = FindClass("UnityEngine.CoreModule", "UnityEngine", "Time");
    if (cTime) {
        mi_Time_get_time = FindMethod(cTime, "get_time", 0);
    }

    inited = true;
}

static void ClearStaminaScreenPos() {
    AcquireSRWLockExclusive(&g_stamLock);
    g_stam[0].hasScreenPos = false;
    g_stam[1].hasScreenPos = false;
    ReleaseSRWLockExclusive(&g_stamLock);
}

void UpdateStaminaData() {
    if (g_isExiting || !g_isGamePlaying) {
        ClearStaminaScreenPos();
        return;
    }

    EnsureStaminaInited();
    void* player = GetCurrentPlayer();
    if (!IsUnityObjectAlive(player)) {
        ClearStaminaScreenPos();
        return;
    }

    void* steed = nullptr;
    if (mi_player_get_steed) {
        typedef void* (*t_get_st)(void*, const void*);
        steed = ((t_get_st)MethodPtr(mi_player_get_steed))(player, mi_player_get_steed);
    }
    if (!steed && off_playerSteed) {
        steed = *(void**)((char*)player + off_playerSteed);
    }
    if (!IsUnityObjectAlive(steed)) {
        ClearStaminaScreenPos();
        return;
    }

    float curStamina = 1.0f;
    if (mi_steed_get_Stamina) {
        typedef float (*t_get_f)(void*, const void*);
        curStamina = ((t_get_f)MethodPtr(mi_steed_get_Stamina))(steed, mi_steed_get_Stamina);
    } else if (off_steedStamina) {
        curStamina = *(float*)((char*)steed + off_steedStamina);
    }
    if (curStamina > 1.0f) curStamina /= 100.0f;
    curStamina = std::clamp(curStamina, 0.0f, 1.0f);

    float currentTime = 0.0f;
    if (mi_Time_get_time) {
        typedef float (*t_get_t)(const void*);
        currentTime = ((t_get_t)MethodPtr(mi_Time_get_time))(mi_Time_get_time);
    }

    float tiredTimer = 0.0f;
    if (off_steedTired) {
        float tVal = *(float*)((char*)steed + off_steedTired);
        if (tVal > currentTime) tiredTimer = tVal - currentTime;
    }

    bool isTired = false;
    if (mi_steed_get_IsTired) {
        typedef bool (*t_get_b)(void*, const void*);
        isTired = ((t_get_b)MethodPtr(mi_steed_get_IsTired))(steed, mi_steed_get_IsTired);
    } else {
        isTired = (tiredTimer > 0.0f);
    }

    float wellFed = 0.0f;
    if (mi_steed_get_WellFedTimer) {
        typedef float (*t_get_f)(void*, const void*);
        wellFed = ((t_get_f)MethodPtr(mi_steed_get_WellFedTimer))(steed, mi_steed_get_WellFedTimer);
    } else if (off_steedWellFed) {
        wellFed = *(float*)((char*)steed + off_steedWellFed);
    }
    if (wellFed < 0.0f) wellFed = 0.0f;

    // Cache invariant steed consumption scale per steed pointer
    static void* s_cachedScaleSteed = nullptr;
    static float s_cachedRunConsumeScale = 1.0f;
    if (steed != s_cachedScaleSteed) {
        s_cachedScaleSteed = steed;
        float runStaminaRate = 0.08f;
        if (mi_steed_get_runStaminaRate) {
            typedef float (*t_get_f)(void*, const void*);
            runStaminaRate = ((t_get_f)MethodPtr(mi_steed_get_runStaminaRate))(steed, mi_steed_get_runStaminaRate);
        } else if (off_steedRunStaminaRate) {
            runStaminaRate = *(float*)((char*)steed + off_steedRunStaminaRate);
        }

        float runSpeed = 3.6f;
        if (mi_steed_get_runSpeed) {
            typedef float (*t_get_f)(void*, const void*);
            runSpeed = ((t_get_f)MethodPtr(mi_steed_get_runSpeed))(steed, mi_steed_get_runSpeed);
        } else if (off_steedRunSpeed) {
            runSpeed = *(float*)((char*)steed + off_steedRunSpeed);
        }

        float denom = std::abs(runStaminaRate) * runSpeed;
        float scaleVal = (denom > 0.0001f) ? (0.08f * 3.6f / denom) : 1.0f;
        scaleVal = std::clamp(scaleVal, 0.75f, 1.50f); // Prevent giant stretched bars on high-endurance mounts/island switches
        s_cachedRunConsumeScale = scaleVal;
    }

    float baseWidth = 60.0f * s_cachedRunConsumeScale;
    float baseHeight = 14.0f;

    // Follow steed._mover.transform.position directly like Abevol
    void* mover = nullptr;
    if (mi_steed_get_mover) {
        typedef void* (*t_get_m)(void*, const void*);
        mover = ((t_get_m)MethodPtr(mi_steed_get_mover))(steed, mi_steed_get_mover);
    }
    if (!mover && off_steedMover) {
        mover = *(void**)((char*)steed + off_steedMover);
    }
    if (mover && !IsUnityObjectAlive(mover)) mover = nullptr;
    void* targetObj = mover ? mover : steed;
    if (!IsUnityObjectAlive(targetObj)) {
        ClearStaminaScreenPos();
        return;
    }

    float scrX = 0.0f, scrY = 0.0f;
    bool hasPos = false;

    void* tr = (fn_get_transform && mi_get_transform) ? fn_get_transform(targetObj, mi_get_transform) : nullptr;
    if (IsUnityObjectAlive(tr) && fn_get_position && mi_get_position) {
        Vector3 wPos = fn_get_position(tr, mi_get_position);
        void* cam = GetGameCamera();
        if (IsUnityObjectAlive(cam) && fn_Camera_WorldToScreenPoint && mi_Camera_WorldToScreenPoint) {
            Vector3 sPos = fn_Camera_WorldToScreenPoint(cam, wPos, mi_Camera_WorldToScreenPoint);
            if (sPos.z > 0.0f && sPos.x >= 0.0f && sPos.x <= 10000.0f) {
                float dispH = g_overlayDisplayHeight.load(std::memory_order_relaxed);
                if (dispH > 0.0f) {
                    scrX = sPos.x;
                    // Unity screen Y is from bottom. Flip to top and add 10px exactly like Abevol:
                    // uiPos.y = (Screen.height - screenPos.y) + 10.0f;
                    scrY = (dispH - sPos.y) + 10.0f;
                    hasPos = true;
                }
            }
        }
    }

    AcquireSRWLockExclusive(&g_stamLock);
    g_stam[0].stamina = curStamina;
    g_stam[0].tired = isTired;
    g_stam[0].tiredTimer = tiredTimer;
    g_stam[0].wellFed = wellFed;
    g_stam[0].screenX = scrX;
    g_stam[0].screenY = scrY;
    g_stam[0].baseWidth = baseWidth;
    g_stam[0].baseHeight = baseHeight;
    g_stam[0].hasScreenPos = hasPos;
    ReleaseSRWLockExclusive(&g_stamLock);
}

void RenderStaminaBar(ImDrawList* dl, int playerIdx) {
    if (g_isExiting || !g_isGamePlaying || playerIdx != 0) return;
    StaminaView v;
    AcquireSRWLockShared(&g_stamLock);
    v = g_stam[0];
    ReleaseSRWLockShared(&g_stamLock);

    ImGuiIO& io = ImGui::GetIO();
    float scale = g_config.uiScale;
    if (scale < 0.75f || scale > 2.5f) scale = 1.0f;

    // Use dynamic width computed from mount stats:
    float barW = v.baseWidth * scale;
    float barH = 6.0f * scale; // Compact, perfectly sized under steed

    float x = 0.0f;
    float y = 0.0f;

    if (g_config.staminaPosMode == 0) { // 0: Under Steed (Directly attached to player mount)
        if (v.hasScreenPos && v.screenX > 0.0f && v.screenX < io.DisplaySize.x) {
            x = std::round(v.screenX - barW * 0.5f);
            y = std::round(v.screenY);
        } else {
            return; // Don't draw disconnected fallback in the middle of nowhere!
        }
    } else if (g_config.staminaPosMode == 1) { // 1: Bottom (HUD)
        barW = 100.0f * scale;
        barH = 8.0f * scale;
        x = io.DisplaySize.x * 0.5f - barW * 0.5f;
        y = io.DisplaySize.y - 70.0f * scale;
    } else if (g_config.staminaPosMode == 2) { // 2: Top-Left (HUD)
        barW = 100.0f * scale;
        barH = 8.0f * scale;
        x = 50.0f * scale;
        y = 70.0f * scale;
    } else { // 3: Top-Right (HUD)
        barW = 100.0f * scale;
        barH = 8.0f * scale;
        x = io.DisplaySize.x - barW - 50.0f * scale;
        y = 70.0f * scale;
    }

    // Color:
    // Cyan #38DCF8 (56, 220, 248) - exact vibrant cyan
    // Amber (245, 180, 40) for low stamina (< 35%)
    // Crimson red (235, 50, 50) when tired
    // Gold (255, 215, 0) when well-fed
    uint32_t col = IM_COL32(56, 220, 248, 255);

    if (v.tired) {
        col = IM_COL32(235, 50, 50, 255);
    } else if (v.wellFed > 0.0f) {
        col = IM_COL32(255, 215, 0, 255); // Golden stamina when well-fed
    } else if (v.stamina < 0.35f) {
        col = IM_COL32(245, 180, 40, 255);
    }

    float fillW = std::clamp(barW * v.stamina, 0.0f, barW);

    if (g_config.staminaStyle == 0 || g_config.staminaPosMode == 0) {
        // Minimalist pixel-art bar (matches reference picture and Abevol behavior):
        // 1px black outline border
        dl->AddRectFilled(ImVec2(x - 1, y - 1), ImVec2(x + barW + 1, y + barH + 1), IM_COL32(0, 0, 0, 240));
        // Dark inner slot background
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + barW, y + barH), IM_COL32(15, 18, 22, 220));

        // Abevol tired duration red bar:
        if (v.tired && v.tiredTimer > 0.0f) {
            float tiredW = std::clamp(barW * (v.tiredTimer / 60.0f), 0.0f, barW);
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + tiredW, y + barH), IM_COL32(235, 50, 50, 255));
        }
        // Abevol well fed duration golden bar:
        else if (v.wellFed > 0.0f) {
            float fedW = std::clamp(barW * (v.wellFed / 60.0f), 0.0f, barW);
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + fedW, y + barH), IM_COL32(255, 215, 0, 255));
        }

        // Stamina fill
        if (fillW > 0.0f) {
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + fillW, y + barH), col);
        }
    } else if (g_config.staminaStyle == 1) {
        // RPG style with border and percentage
        dl->AddRectFilled(ImVec2(x - 2, y - 2), ImVec2(x + barW + 2, y + barH + 2), IM_COL32(12, 12, 14, 230));
        dl->AddRect(ImVec2(x - 2, y - 2), ImVec2(x + barW + 2, y + barH + 2), IM_COL32(120, 100, 60, 220));
        if (fillW > 0.0f) {
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + fillW, y + barH), col);
        }
        char bufTxt[16];
        snprintf(bufTxt, sizeof(bufTxt), "%d%%", (int)(v.stamina * 100.0f));
        ImVec2 tsz = ImGui::CalcTextSize(bufTxt);
        dl->AddText(ImVec2(x + (barW - tsz.x) * 0.5f, y + barH + 2), col, bufTxt);
    } else if (g_config.staminaStyle == 2) {
        // Retro segmented bar (8 segments)
        int totalBlocks = 8;
        int activeBlocks = (int)std::ceil(v.stamina * totalBlocks);
        float segSpacing = 2.0f;
        float blockW = (barW - (totalBlocks - 1) * segSpacing) / totalBlocks;

        dl->AddRectFilled(ImVec2(x - 2, y - 2), ImVec2(x + barW + 2, y + barH + 2), IM_COL32(0, 0, 0, 240));
        for (int b = 0; b < totalBlocks; b++) {
            float bx = x + b * (blockW + segSpacing);
            uint32_t bcol = (b < activeBlocks) ? col : IM_COL32(35, 38, 45, 200);
            dl->AddRectFilled(ImVec2(bx, y), ImVec2(bx + blockW, y + barH), bcol);
        }
    } else {
        // Dual / Classic bar
        dl->AddRectFilled(ImVec2(x - 1, y - 1), ImVec2(x + barW + 1, y + barH + 1), IM_COL32(0, 0, 0, 240));
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + barW, y + barH), IM_COL32(20, 22, 28, 200));
        if (fillW > 0.0f) {
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + fillW, y + barH), col);
        }
    }
}
