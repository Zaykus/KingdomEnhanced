#include "monitor_hud.h"
#include "monitor_data.h"
#include "monitor_reader.h"
#include "monitor_catalog.h"
#include "config.h"
#include "i18n.h"
#include "arabic_shaper.h"
#include "fonts.h"
#include "imgui.h"
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>

bool g_showMonitorHud = true;
bool g_showKingdomCard = true;
bool g_showAlertsBanner = true;
bool g_showProximityInspector = false; // Disabled to keep screen clean

extern bool g_menuVisible;
void SetActiveTab(int tab);

// Helper to draw text with a 1px black drop shadow
static void DrawShadowText(ImDrawList* dl, float x, float y, ImU32 col, const char* text) {
    dl->AddText(ImVec2(x + 1.0f, y + 1.0f), IM_COL32(0, 0, 0, 240), text);
    dl->AddText(ImVec2(x, y), col, text);
}

// 5x5 pixel bitmap icon renderer matching original mod
static void DrawHudIcon(ImDrawList* dl, float x, float y, const char* kind, float scale) {
    const char* pattern[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
    ImU32 col = IM_COL32(222, 186, 115, 255); // Default Gold #DEBA73

    if (strcmp(kind, "person") == 0) {
        pattern[0] = "01110";
        pattern[1] = "01110";
        pattern[2] = "00100";
        pattern[3] = "11111";
        pattern[4] = "01010";
    } else if (strcmp(kind, "coin") == 0) {
        pattern[0] = "01110";
        pattern[1] = "11111";
        pattern[2] = "11011";
        pattern[3] = "11111";
        pattern[4] = "01110";
    } else if (strcmp(kind, "gem") == 0) {
        pattern[0] = "01110";
        pattern[1] = "11111";
        pattern[2] = "11111";
        pattern[3] = "01110";
        pattern[4] = "00100";
        col = IM_COL32(196, 143, 220, 255); // Purple #C48FDC
    } else if (strcmp(kind, "bag") == 0) {
        pattern[0] = "01110";
        pattern[1] = "00100";
        pattern[2] = "01110";
        pattern[3] = "11111";
        pattern[4] = "11111";
    } else if (strcmp(kind, "hammer") == 0) {
        pattern[0] = "11110";
        pattern[1] = "11110";
        pattern[2] = "00100";
        pattern[3] = "00100";
        pattern[4] = "00100";
    } else if (strcmp(kind, "bow") == 0) {
        pattern[0] = "01100";
        pattern[1] = "01010";
        pattern[2] = "01001";
        pattern[3] = "01010";
        pattern[4] = "01100";
    } else if (strcmp(kind, "shield") == 0) {
        pattern[0] = "11111";
        pattern[1] = "10101";
        pattern[2] = "10101";
        pattern[3] = "01110";
        pattern[4] = "00100";
    } else if (strcmp(kind, "wheat") == 0) {
        pattern[0] = "10101";
        pattern[1] = "01110";
        pattern[2] = "10101";
        pattern[3] = "01110";
        pattern[4] = "00100";
        col = IM_COL32(125, 201, 171, 255); // Mint Green #7DC9AB
    } else if (strcmp(kind, "tower") == 0) {
        pattern[0] = "10101";
        pattern[1] = "11111";
        pattern[2] = "11111";
        pattern[3] = "11011";
        pattern[4] = "11011";
    } else if (strcmp(kind, "horse") == 0) {
        pattern[0] = "00011";
        pattern[1] = "00111";
        pattern[2] = "11110";
        pattern[3] = "11110";
        pattern[4] = "10010";
    } else if (strcmp(kind, "stamina") == 0) {
        pattern[0] = "00110";
        pattern[1] = "01100";
        pattern[2] = "11111";
        pattern[3] = "00110";
        pattern[4] = "01100";
    } else if (strcmp(kind, "clock") == 0) {
        pattern[0] = "01110";
        pattern[1] = "10101";
        pattern[2] = "10111";
        pattern[3] = "10001";
        pattern[4] = "01110";
        col = IM_COL32(166, 206, 230, 255); // Sky Blue
    } else if (strcmp(kind, "bank") == 0) {
        pattern[0] = "00100";
        pattern[1] = "01110";
        pattern[2] = "11111";
        pattern[3] = "01010";
        pattern[4] = "11111";
        col = IM_COL32(238, 205, 118, 255); // Vault Gold
    } else {
        pattern[0] = "01110";
        pattern[1] = "11111";
        pattern[2] = "11111";
        pattern[3] = "11111";
        pattern[4] = "01110";
    }

    float pSize = 2.4f * scale;
    float pStep = 2.8f * scale;

    for (int r = 0; r < 5; r++) {
        const char* row = pattern[r];
        if (!row) continue;
        for (int c = 0; c < 5; c++) {
            if (row[c] == '1') {
                float px = x + c * pStep;
                float py = y + r * pStep;
                // Black drop shadow
                dl->AddRectFilled(ImVec2(px + 1.0f, py + 1.0f), ImVec2(px + pSize + 1.0f, py + pSize + 1.0f), IM_COL32(0, 0, 0, 240));
                // Colored pixel cell
                dl->AddRectFilled(ImVec2(px, py), ImVec2(px + pSize, py + pSize), col);
            }
        }
    }
}

void RenderMonitorHud() {
    if (!g_showMonitorHud && !g_config.showTopBarHud) return;

    static MonitorSnapshot s_localHudSnap;
    static DWORD s_lastHudSnapTick = 0;
    DWORD now = GetTickCount();

    if (now - s_lastHudSnapTick >= 200 || !s_localHudSnap.playing) {
        s_localHudSnap = GetMonitorSnapshotCopy();
        s_lastHudSnapTick = now;
    }
    const auto& snap = s_localHudSnap;
    if (!snap.playing) return;

    float scale = g_config.uiScale;
    if (scale < 0.75f || scale > 2.5f) scale = 1.0f;

    ImFont* hudFont = g_config.boldFont ? g_fontDefaultBold : g_fontDefault;
    if (GetLanguage() == Lang::Korean) {
        hudFont = g_config.boldFont ? g_fontKoreanBold : g_fontKorean;
    } else if (GetLanguage() == Lang::Chinese) {
        hudFont = g_config.boldFont ? g_fontChineseBold : g_fontChinese;
    }
    if (!hudFont) hudFont = g_fontDefault;
    if (hudFont) ImGui::PushFont(hudFont);

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    ImVec2 mousePos = ImGui::GetIO().MousePos;
    float screenW = ImGui::GetIO().DisplaySize.x;
    float screenH = ImGui::GetIO().DisplaySize.y;

    const char* phaseRaw = (snap.phase == DayPhase::Night) ? TR_RAW("PHASE_NIGHT") :
                           (snap.phase == DayPhase::BloodMoon) ? TR_RAW("PHASE_BLOOD_MOON") :
                           (snap.phase == DayPhase::Dusk) ? TR_RAW("PHASE_DUSK") : TR_RAW("PHASE_DAY");

    const char* seasonRaw = (snap.season == SeasonType::Summer) ? TR_RAW("SEASON_SUMMER") :
                            (snap.season == SeasonType::Autumn) ? TR_RAW("SEASON_AUTUMN") :
                            (snap.season == SeasonType::Winter) ? TR_RAW("SEASON_WINTER") : TR_RAW("SEASON_SPRING");

    auto ShapeHudStr = [](const char* rawFmt, auto&&... args) -> std::string {
        char tmp[512];
        snprintf(tmp, sizeof(tmp), rawFmt, args...);
        tmp[sizeof(tmp) - 1] = '\0';
        return IsRTL() ? ShapeDynamic(tmp) : std::string(tmp);
    };

    // ── 0. Top-Center Status Bar HUD (Time / Phase / Day / Coins / Bank / Gems) ──
    if (g_config.showTopBarHud) {
        int hours = (int)snap.currentTime;
        if (hours < 0) hours = 0;
        if (hours > 23) hours = hours % 24;
        int mins = (int)((snap.currentTime - (float)((int)snap.currentTime)) * 60.0f);
        if (mins < 0) mins = 0;
        if (mins > 59) mins = 59;

        char clockBuf[32];
        if (g_config.use12HourClock) {
            int h12 = hours % 12;
            if (h12 == 0) h12 = 12;
            const char* ampm = (hours >= 12) ? "PM" : "AM";
            snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d %s", h12, mins, ampm);
        } else {
            snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", hours, mins);
        }

        // Compute subtle Nightfall / Dawn countdown from in-game clock (Night starts 20:00, Dawn 05:00)
        float remHours = 0.0f;
        const char* nextPhaseRaw = nullptr;
        if (snap.currentTime >= 5.0f && snap.currentTime < 20.0f) {
            remHours = 20.0f - snap.currentTime;
            nextPhaseRaw = TR_RAW("PHASE_NIGHT");
        } else {
            remHours = (snap.currentTime >= 20.0f) ? (29.0f - snap.currentTime) : (5.0f - snap.currentTime);
            nextPhaseRaw = TR_RAW("PHASE_DAY");
        }
        int remH = (int)remHours;
        int remM = (int)((remHours - (float)remH) * 60.0f);
        if (remM < 0) remM = 0;
        if (remM > 59) remM = 59;

        std::string segTime  = ShapeHudStr("%s (%s · %s %dh%02dm)", clockBuf, phaseRaw, nextPhaseRaw, remH, remM);
        std::string segDay   = ShapeHudStr("%s %d  ·  %s", TR_RAW("LBL_DAY_WORD"), snap.day, seasonRaw);
        std::string segBM;
        if (!g_config.bloodMoonDisabled && snap.daysUntilBloodMoon >= 0) {
            if (snap.daysUntilBloodMoon == 0) {
                segBM = ShapeHudStr("%s", TR_RAW("HUD_BM_TONIGHT"));
            } else {
                segBM = ShapeHudStr(TR_RAW("HUD_BM_IN_DAYS"), snap.daysUntilBloodMoon);
            }
        }
        std::string segCoins = ShapeHudStr("%s: %d/%d", TR_RAW("HUD_COINS_WORD"), snap.player.coins, snap.player.bagTotal > 0 ? snap.player.bagTotal : 30);
        // Only show Bank segment when the bank vault is actually unlocked to avoid "Bank: 0" clutter
        std::string segBank  = snap.bankUnlocked ? ShapeHudStr("%s: %d", TR_RAW("HUD_BANK_WORD"), snap.bankCoins) : std::string();
        std::string segGems  = ShapeHudStr("%s: %d", TR_RAW("HUD_GEMS_WORD"), snap.player.gems);

        float iconW = 16.0f * scale;
        float gapW = 18.0f * scale;
        float wTime  = iconW + ImGui::CalcTextSize(segTime.c_str()).x;
        float wDay   = ImGui::CalcTextSize(segDay.c_str()).x;
        float wBM    = segBM.empty() ? 0.0f : ImGui::CalcTextSize(segBM.c_str()).x;
        float wCoins = iconW + ImGui::CalcTextSize(segCoins.c_str()).x;
        float wBank  = segBank.empty() ? 0.0f : (iconW + ImGui::CalcTextSize(segBank.c_str()).x);
        float wGems  = iconW + ImGui::CalcTextSize(segGems.c_str()).x;

        int activeGaps = 3 + (segBank.empty() ? 0 : 1) + (segBM.empty() ? 0 : 1);
        float pillW = wTime + wDay + wBM + wCoins + wBank + wGems + (gapW * (float)activeGaps) + 28.0f * scale;
        float pillH = 26.0f * scale;
        float pillX = (screenW - pillW) * 0.5f;
        float pillY = 8.0f * scale;

        ImVec2 pMin(pillX, pillY);
        ImVec2 pMax(pillX + pillW, pillY + pillH);

        float bgAlpha = std::clamp(g_config.topBarAlpha, 0.0f, 1.0f);
        int fillA = (int)(bgAlpha * 255.0f);
        int borderA = (snap.phase == DayPhase::BloodMoon)
            ? (int)(std::clamp(bgAlpha + 0.35f, 0.35f, 1.0f) * 220.0f)
            : (bgAlpha <= 0.01f ? 50 : (int)(std::clamp(bgAlpha * 0.85f + 0.15f, 0.20f, 1.0f) * 165.0f));
        dl->AddRectFilled(pMin, pMax, IM_COL32(14, 16, 20, fillA), 6.0f * scale);
        ImU32 borderCol = (snap.phase == DayPhase::BloodMoon) ? IM_COL32(231, 76, 60, borderA) : IM_COL32(160, 130, 80, borderA);
        dl->AddRect(pMin, pMax, borderCol, 6.0f * scale, 0, 1.2f * scale);

        float cx = pillX + 14.0f * scale;
        float ty = pillY + (pillH - ImGui::GetFontSize()) * 0.5f;
        float iy = pillY + (pillH - 14.0f * scale) * 0.5f;

        ImU32 phaseCol = (snap.phase == DayPhase::BloodMoon) ? IM_COL32(255, 95, 85, 255) :
                         (snap.phase == DayPhase::Night) ? IM_COL32(150, 195, 245, 255) :
                         (snap.phase == DayPhase::Dusk) ? IM_COL32(245, 175, 100, 255) : IM_COL32(245, 225, 155, 255);
        ImU32 bmCol = (snap.daysUntilBloodMoon == 0) ? IM_COL32(255, 85, 75, 255) :
                      (snap.daysUntilBloodMoon <= 2) ? IM_COL32(250, 155, 85, 255) : IM_COL32(215, 165, 155, 255);

        if (IsRTL()) {
            // RTL visual flow: Gems | [Bank] | Coins | [Blood Moon] | Day | Time
            DrawHudIcon(dl, cx, iy, "gem", scale);
            cx += iconW;
            DrawShadowText(dl, cx, ty, IM_COL32(210, 160, 240, 255), segGems.c_str());
            cx += ImGui::CalcTextSize(segGems.c_str()).x + gapW * 0.5f;
            dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
            cx += gapW * 0.5f;

            if (!segBank.empty()) {
                DrawHudIcon(dl, cx, iy, "bank", scale);
                cx += iconW;
                DrawShadowText(dl, cx, ty, IM_COL32(135, 220, 165, 255), segBank.c_str());
                cx += ImGui::CalcTextSize(segBank.c_str()).x + gapW * 0.5f;
                dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
                cx += gapW * 0.5f;
            }

            DrawHudIcon(dl, cx, iy, "coin", scale);
            cx += iconW;
            DrawShadowText(dl, cx, ty, IM_COL32(245, 215, 110, 255), segCoins.c_str());
            cx += ImGui::CalcTextSize(segCoins.c_str()).x + gapW * 0.5f;
            dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
            cx += gapW * 0.5f;

            if (!segBM.empty()) {
                DrawShadowText(dl, cx, ty, bmCol, segBM.c_str());
                cx += wBM + gapW * 0.5f;
                dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
                cx += gapW * 0.5f;
            }

            DrawShadowText(dl, cx, ty, IM_COL32(215, 225, 232, 255), segDay.c_str());
            cx += wDay + gapW * 0.5f;
            dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
            cx += gapW * 0.5f;

            DrawHudIcon(dl, cx, iy, "clock", scale);
            cx += iconW;
            DrawShadowText(dl, cx, ty, phaseCol, segTime.c_str());
        } else {
            // 1. Clock & Phase
            DrawHudIcon(dl, cx, iy, "clock", scale);
            cx += iconW;
            DrawShadowText(dl, cx, ty, phaseCol, segTime.c_str());
            cx += ImGui::CalcTextSize(segTime.c_str()).x + gapW * 0.5f;
            dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
            cx += gapW * 0.5f;

            // 2. Day & Season
            DrawShadowText(dl, cx, ty, IM_COL32(215, 225, 232, 255), segDay.c_str());
            cx += wDay + gapW * 0.5f;
            dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
            cx += gapW * 0.5f;

            // 2b. Blood Moon Countdown
            if (!segBM.empty()) {
                DrawShadowText(dl, cx, ty, bmCol, segBM.c_str());
                cx += wBM + gapW * 0.5f;
                dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
                cx += gapW * 0.5f;
            }

            // 3. Purse Coins
            DrawHudIcon(dl, cx, iy, "coin", scale);
            cx += iconW;
            DrawShadowText(dl, cx, ty, IM_COL32(245, 215, 110, 255), segCoins.c_str());
            cx += ImGui::CalcTextSize(segCoins.c_str()).x + gapW * 0.5f;
            dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
            cx += gapW * 0.5f;

            // 4. Bank Vault Coins (only when bank is unlocked)
            if (!segBank.empty()) {
                DrawHudIcon(dl, cx, iy, "bank", scale);
                cx += iconW;
                DrawShadowText(dl, cx, ty, IM_COL32(135, 220, 165, 255), segBank.c_str());
                cx += ImGui::CalcTextSize(segBank.c_str()).x + gapW * 0.5f;
                dl->AddLine(ImVec2(cx, pillY + 5.0f * scale), ImVec2(cx, pillY + pillH - 5.0f * scale), IM_COL32(70, 80, 90, 180), 1.0f);
                cx += gapW * 0.5f;
            }

            // 5. Gems
            DrawHudIcon(dl, cx, iy, "gem", scale);
            cx += iconW;
            DrawShadowText(dl, cx, ty, IM_COL32(210, 160, 240, 255), segGems.c_str());
        }
    }

    if (!g_showMonitorHud || !g_showKingdomCard) {
        if (hudFont) ImGui::PopFont();
        return;
    }

    float startX = 18.0f * scale;
    float rowH = 19.5f * scale;
    int extraRows = 0;
    if (snap.peasants > 0) extraRows++;
    if (snap.pikemen > 0) extraRows++;
    if (snap.ninjas > 0) extraRows++;
    if (snap.berserkers > 0) extraRows++;
    if (snap.javelinThrowers > 0) extraRows++;
    float totalH = 46.0f * scale + (12.0f + (float)extraRows) * rowH + 30.0f * scale;
    float startY = screenH - totalH - 18.0f * scale;

    // ── 1. Header: Title & Subtitle ─────────────────────────────────────────
    const char* headerTitle = TR("HUD_TITLE");
    DrawShadowText(dl, startX, startY, IM_COL32(222, 186, 115, 255), headerTitle);

    int monH = (int)snap.currentTime;
    if (monH < 0) monH = 0;
    if (monH > 23) monH = monH % 24;
    int monM = (int)((snap.currentTime - (float)((int)snap.currentTime)) * 60.0f);
    if (monM < 0) monM = 0;
    if (monM > 59) monM = 59;
    char monClock[32];
    if (g_config.use12HourClock) {
        int h12 = monH % 12;
        if (h12 == 0) h12 = 12;
        snprintf(monClock, sizeof(monClock), "%02d:%02d %s", h12, monM, (monH >= 12) ? "PM" : "AM");
    } else {
        snprintf(monClock, sizeof(monClock), "%02d:%02d", monH, monM);
    }

    std::string headerSub = ShapeHudStr("%s %d   /   %s %d   /   %s (%s) - %s",
             TR_RAW("LBL_ISLAND_WORD"), snap.island, TR_RAW("LBL_DAY_WORD"), snap.day, monClock, phaseRaw, seasonRaw);
    DrawShadowText(dl, startX, startY + 22.0f * scale, IM_COL32(166, 186, 196, 255), headerSub.c_str());

    // 1px separator line
    dl->AddLine(ImVec2(startX, startY + 44.0f * scale), ImVec2(startX + 300.0f * scale, startY + 44.0f * scale), IM_COL32(60, 75, 82, 220), 1.0f);

    // ── 2. Information Rows with 5x5 Pixel Icons ────────────────────────────
    float curY = startY + 52.0f * scale;
    ImU32 textWhite = IM_COL32(225, 230, 235, 255);

    auto DrawItemRow = [&](const char* iconKind, const char* str) {
        DrawHudIcon(dl, startX + 6.0f * scale, curY + 2.0f * scale, iconKind, scale);
        DrawShadowText(dl, startX + 26.0f * scale, curY, textWhite, str);
        curY += rowH;
    };

    // 1. Player
    DrawItemRow("person", ShapeHudStr("P%d", snap.player.id + 1).c_str());

    // 2. Coins
    DrawItemRow("coin", ShapeHudStr("%s %d", TR_RAW("HUD_COINS_WORD"), snap.player.coins).c_str());

    // 3. Gems
    DrawItemRow("gem", ShapeHudStr("%s %d", TR_RAW("HUD_GEMS_WORD"), snap.player.gems).c_str());

    // 4. Bag Resources
    DrawItemRow("bag", TR_FMT("HUD_BAG_FMT", snap.player.coins + snap.player.gems, snap.player.bagTotal).c_str());

    // 5. Unemployed Peasants (if any recruited)
    if (snap.peasants > 0) {
        DrawItemRow("person", ShapeHudStr("%s %d", TR_RAW("UNIT_PEASANT"), snap.peasants).c_str());
    }

    // 6. Builders / Workers
    DrawItemRow("hammer", ShapeHudStr("%s %d", TR_RAW("UNIT_BUILDER"), snap.builders).c_str());

    // 7. Archers
    DrawItemRow("bow", ShapeHudStr("%s %d", TR_RAW("UNIT_ARCHER"), snap.archers).c_str());

    // 8. Knights & Squires
    if (snap.squires > 0 || snap.promotedKnights > 0) {
        DrawItemRow("shield", ShapeHudStr("%s %d (%s %d / %s %d)",
            TR_RAW("UNIT_KNIGHT"), snap.knights, TR_RAW("UNIT_SQUIRE"), snap.squires, TR_RAW("UNIT_KNIGHT"), snap.promotedKnights).c_str());
    } else {
        DrawItemRow("shield", ShapeHudStr("%s %d", TR_RAW("UNIT_KNIGHT"), snap.knights).c_str());
    }

    // 9. DLC Special Combat Units
    if (snap.pikemen > 0) {
        DrawItemRow("shield", ShapeHudStr("%s %d", TR_RAW("UNIT_PIKEMAN"), snap.pikemen).c_str());
    }
    if (snap.ninjas > 0) {
        DrawItemRow("bow", ShapeHudStr("%s %d", TR_RAW("UNIT_NINJA"), snap.ninjas).c_str());
    }
    if (snap.berserkers > 0) {
        DrawItemRow("hammer", ShapeHudStr("%s %d", TR_RAW("UNIT_BERSERKER"), snap.berserkers).c_str());
    }
    if (snap.javelinThrowers > 0) {
        DrawItemRow("bow", ShapeHudStr("%s %d", TR_RAW("UNIT_JAVELIN"), snap.javelinThrowers).c_str());
    }

    // 10. Farmers
    DrawItemRow("wheat", ShapeHudStr("%s %d", TR_RAW("UNIT_FARMER"), snap.farmers).c_str());

    // 11. Vagrants / Beggars
    DrawItemRow("person", ShapeHudStr("%s %d", TR_RAW("UNIT_BEGGAR"), snap.vagrants).c_str());

    // 10. Tech
    const char* techRaw = snap.ironUnlocked ? TR_RAW("HUD_TECH_IRON") :
                          (snap.stoneUnlocked ? TR_RAW("HUD_TECH_STONE") : TR_RAW("HUD_TECH_WOOD"));
    DrawItemRow("tower", TR_FMT("HUD_TECH_FMT", techRaw).c_str());

    // 11. Mount & State
    auto TranslateMountName = [](const std::string& m) -> const char* {
        if (m == "Default Horse" || m == "Horse") return TR_RAW("MOUNT_DEFAULT_HORSE");
        if (m == "Swift Horse") return TR_RAW("MOUNT_FAST_HORSE");
        if (m == "Stamina Horse") return TR_RAW("MOUNT_STAMINA_HORSE");
        if (m == "Burst Horse") return TR_RAW("MOUNT_BURST_HORSE");
        if (m == "Warhorse") return TR_RAW("MOUNT_WARHORSE");
        if (m == "Griffin") return TR_RAW("MOUNT_GRIFFIN");
        if (m == "Great Stag") return TR_RAW("MOUNT_STAG");
        if (m == "Great Bear") return TR_RAW("MOUNT_BEAR");
        if (m == "Lizard") return TR_RAW("MOUNT_LIZARD");
        if (m == "Unicorn") return TR_RAW("MOUNT_UNICORN");
        if (m == "Undead Steed") return TR_RAW("MOUNT_UNDEAD");
        if (m == "Dire Wolf") return TR_RAW("MOUNT_WOLF");
        if (m == "Sleipnir") return TR_RAW("MOUNT_SLEIPNIR");
        if (m == "Kelpie") return TR_RAW("MOUNT_KELPIE");
        if (m == "Golden Boar") return TR_RAW("MOUNT_BOAR");
        if (m == "Day & Night Horse") return TR_RAW("MOUNT_DAYNIGHT");
        if (m == "Cat Cart") return TR_RAW("MOUNT_CATCART");
        if (m == "Stag Beetle") return TR_RAW("MOUNT_BEETLE");
        if (m == "Pegasus") return TR_RAW("MOUNT_PEGASUS");
        if (m == "Cerberus") return TR_RAW("MOUNT_CERBERUS");
        if (m == "Chimera") return TR_RAW("MOUNT_CHIMERA");
        if (m == "Donkey") return TR_RAW("MOUNT_DONKEY");
        if (m == "Hippocampus") return TR_RAW("MOUNT_HIPPOCAMPUS");
        if (m == "Molossian Hound") return TR_RAW("MOUNT_HOUND");
        if (m == "Spider") return TR_RAW("MOUNT_SPIDER");
        if (m == "Gamigin") return TR_RAW("MOUNT_GAMIGIN");
        if (m == "Rainbow Pony") return TR_RAW("MOUNT_RAINBOW");
        if (m == "Reindeer") return TR_RAW("MOUNT_REINDEER");
        if (m == "Sun Chariot") return TR_RAW("MOUNT_CHARIOT");
        if (m == "Golem") return TR_RAW("MOUNT_GOLEM");
        if (m == "Camel") return TR_RAW("MOUNT_CAMEL");
        if (m == "Crocodile") return TR_RAW("MOUNT_CROCODILE");
        if (m == "Black Cat") return TR_RAW("MOUNT_BLACK_CAT");
        if (m == "Scarab") return TR_RAW("MOUNT_SCARAB");
        if (m == "Scorpion") return TR_RAW("MOUNT_SCORPION");
        if (m == "Egypt Chariot") return TR_RAW("MOUNT_EGYPT_CHARIOT");
        if (m == "Skeleton Horse") return TR_RAW("MOUNT_SKELETON_HORSE");
        return m.c_str();
    };
    const char* mountDisplay = TranslateMountName(snap.player.mountName);
    const char* mountState = snap.player.isTired ? TR_RAW("HUD_MOUNT_TIRED") :
                            (snap.player.fedTime > 0.0f ? TR_RAW("HUD_MOUNT_FED") : TR_RAW("HUD_MOUNT_NORMAL"));
    DrawItemRow("horse", TR_FMT("HUD_MOUNT_FMT", mountDisplay, mountState).c_str());

    // 12. Stamina & Fed status
    if (snap.player.fedTime > 0.0f) {
        DrawItemRow("stamina", TR_FMT("HUD_STAMINA_FED_FMT", snap.player.stamina, snap.player.fedTime).c_str());
    } else {
        DrawItemRow("stamina", TR_FMT("HUD_STAMINA_FMT", snap.player.stamina).c_str());
    }

    // ── 3. Bottom Hotkey Action: F4 Collapse Only ───────────────────────────
    float barY = curY + 6.0f * scale;
    const char* collapseBtn = TR("HUD_COLLAPSE_BTN");
    ImVec2 tsz = ImGui::CalcTextSize(collapseBtn);
    float bW = tsz.x + 14.0f * scale;
    float bH = 22.0f * scale;
    ImVec2 minPt(startX, barY);
    ImVec2 maxPt(startX + bW, barY + bH);
    bool hovered = (mousePos.x >= minPt.x && mousePos.x <= maxPt.x && mousePos.y >= minPt.y && mousePos.y <= maxPt.y);

    if (hovered && ImGui::IsMouseClicked(0)) {
        g_showMonitorHud = false;
    }

    if (hovered) {
        dl->AddRectFilled(minPt, maxPt, IM_COL32(40, 50, 60, 180), 3.0f * scale);
        dl->AddLine(ImVec2(minPt.x, maxPt.y - 1.0f), ImVec2(maxPt.x, maxPt.y - 1.0f), IM_COL32(222, 186, 115, 255), 1.5f * scale);
    }
    DrawShadowText(dl, minPt.x + 6.0f * scale, minPt.y + 2.0f * scale, hovered ? IM_COL32(245, 250, 255, 255) : IM_COL32(170, 180, 190, 255), collapseBtn);

    // ── 4. Tactical Warning Banner (Above Status if Active) ─────────────────
    if (g_showAlertsBanner) {
        bool hasWarning = (snap.wallAlert.leftBreached || snap.wallAlert.rightBreached || !snap.enemyClusters.empty());
        if (hasWarning) {
            float alertY = startY - 26.0f * scale;
            std::string alertStr;
            if (snap.wallAlert.leftBreached) {
                alertStr = TR("ALERT_WEST_BREACH");
            } else if (snap.wallAlert.rightBreached) {
                alertStr = TR("ALERT_EAST_BREACH");
            } else if (!snap.enemyClusters.empty()) {
                alertStr = TR_FMT("ALERT_GREED_APPROACH", snap.enemyClusters[0].distance);
            }
            DrawShadowText(dl, startX, alertY, IM_COL32(242, 107, 92, 255), alertStr.c_str());
        }
    }

    if (hudFont) ImGui::PopFont();
}
