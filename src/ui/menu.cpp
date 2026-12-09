#include "menu.h"
#include <windows.h>
#include <shellapi.h>
#include "imgui.h"
#include "fonts.h"
#include "i18n.h"
#include "config.h"
#include "build_config.h"
#include "updater.h"
#include "cheats.h"
#include "spawner.h"
#include "lab.h"
#include "hard.h"
#include "monitor_view.h"
#include "monitor_reader.h"
#if KE_ENABLE_MUSIC_HUB
#include "music_player.h"
#endif
#include "stamina.h"
#include "il2cpp.h"
#include "arabic_shaper.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <string>
#include <vector>

static int s_activeTab = 0;

int GetActiveTab() {
    return s_activeTab;
}

void SetActiveTab(int tab) {
    s_activeTab = tab;
}

static inline void RenderSliderLabel(const char* label) {
    if (!label) return;
    const char* id_pos = strstr(label, "##");
    if (id_pos) {
        ImGui::TextUnformatted(label, id_pos);
    } else {
        ImGui::TextUnformatted(label);
    }
}

static inline void ToastToggle(const char* labelKey, bool enabled) {
    std::string msg = TR_FMT("TOAST_TOGGLE_FMT", TR_RAW(labelKey), TR_RAW(enabled ? "STATE_ON" : "STATE_OFF"));
    AddToast(TR_RAW("TOAST_MOD_TAG"), enabled ? LogType::Success : LogType::Info, "%s", msg.c_str());
}

static inline void DrawAlignedText(const ImVec4& col, const char* text) {
    if (!text) return;
    if (IsRTL()) {
        float startX = ImGui::GetCursorPosX();
        float availW = ImGui::GetContentRegionAvail().x;
        float textW = ImGui::CalcTextSize(text).x;
        if (availW > textW) {
            ImGui::SetCursorPosX(startX + availW - textW);
        }
    }
    ImGui::TextColored(col, "%s", text);
}

static inline void DrawAlignedTextPlain(const char* text) {
    if (!text) return;
    if (IsRTL()) {
        float startX = ImGui::GetCursorPosX();
        float availW = ImGui::GetContentRegionAvail().x;
        float textW = ImGui::CalcTextSize(text).x;
        if (availW > textW) {
            ImGui::SetCursorPosX(startX + availW - textW);
        }
    }
    ImGui::TextUnformatted(text);
}

static inline void PrepareRTLWidgetRight(const char* label, float widgetW, const char* id_pos) {
    float startX = ImGui::GetCursorPosX();
    float availW = ImGui::GetContentRegionAvail().x;
    float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
    ImVec2 labelSize = label ? ImGui::CalcTextSize(label, id_pos) : ImVec2(0.0f, 0.0f);

    float boxX = startX + availW - widgetW;
    if (boxX < startX) boxX = startX;
    float textX = boxX - spacing - labelSize.x;
    if (textX < startX) textX = startX;

    ImGui::SetCursorPosX(textX);
    ImGui::AlignTextToFramePadding();
    RenderSliderLabel(label);
    ImGui::SameLine();
    ImGui::SetCursorPosX(boxX);
}

static inline bool CheckboxSaved(const char* label, bool* v) {
    if (IsRTL()) {
        const char* id_pos = label ? strstr(label, "##") : nullptr;
        ImGui::PushID(label);
        PrepareRTLWidgetRight(label, ImGui::GetFrameHeight(), id_pos);
        bool res = (ImGui::Checkbox)("##cb", v);
        ImGui::PopID();
        return res;
    }
    return (ImGui::Checkbox)(label, v);
}

static inline bool RadioButtonSavedBool(const char* label, bool active) {
    if (IsRTL()) {
        const char* id_pos = label ? strstr(label, "##") : nullptr;
        ImGui::PushID(label);
        PrepareRTLWidgetRight(label, ImGui::GetFrameHeight(), id_pos);
        bool res = ImGui::RadioButton("##rb", active);
        ImGui::PopID();
        return res;
    }
    return ImGui::RadioButton(label, active);
}

static inline bool RadioButtonSavedInt(const char* label, int* v, int v_button) {
    if (IsRTL()) {
        const char* id_pos = label ? strstr(label, "##") : nullptr;
        ImGui::PushID(label);
        PrepareRTLWidgetRight(label, ImGui::GetFrameHeight(), id_pos);
        bool res = ImGui::RadioButton("##rb", v, v_button);
        ImGui::PopID();
        return res;
    }
    return ImGui::RadioButton(label, v, v_button);
}

struct SliderLayoutMetrics {
    float startX = 0.0f;
    float availW = 0.0f;
    float btnSize = 0.0f;
    float spacing = 0.0f;
    float labelW = 0.0f;
    float trackW = 120.0f;
    float trackX = 0.0f;
    float btnX = 0.0f;
    float textX = 0.0f;
    bool singleLine = true;
};

static inline SliderLayoutMetrics ComputeSliderLayout(const char* label) {
    SliderLayoutMetrics m;
    m.startX = ImGui::GetCursorPosX();
    m.availW = ImGui::GetContentRegionAvail().x;
    m.btnSize = ImGui::GetFrameHeight();
    m.spacing = ImGui::GetStyle().ItemInnerSpacing.x;

    const char* id_pos = label ? strstr(label, "##") : nullptr;
    m.labelW = label ? ImGui::CalcTextSize(label, id_pos).x : 0.0f;

    float maxTrackW = m.availW - m.labelW - m.btnSize - (m.spacing * 3.0f);
    float scale = (g_config.uiScale > 0.5f) ? g_config.uiScale : 1.0f;
    float desiredTrackW = 240.0f * scale;
    m.singleLine = (maxTrackW >= 110.0f);
    m.trackW = m.singleLine ? ((desiredTrackW < maxTrackW) ? desiredTrackW : maxTrackW)
                            : (m.availW - m.btnSize - m.spacing);
    if (m.trackW < 50.0f) m.trackW = 50.0f;

    if (IsRTL()) {
        float rightX = m.startX + m.availW;
        if (m.singleLine) {
            m.trackX = rightX - m.trackW;
            m.btnX = m.trackX - m.spacing - m.btnSize;
            m.textX = m.btnX - m.spacing - m.labelW;
            if (m.textX < m.startX) m.textX = m.startX;
        } else {
            m.textX = rightX - m.labelW;
            if (m.textX < m.startX) m.textX = m.startX;
            m.btnX = m.startX;
            m.trackX = m.btnX + m.btnSize + m.spacing;
        }
    }
    return m;
}

static inline bool SliderFloatSaved(const char* label, float* v, float v_min, float v_max, const char* format = "%.2fx", float default_val = 1.0f) {
    ImGui::PushID(label);
    SliderLayoutMetrics m = ComputeSliderLayout(label);
    bool changed = false;

    if (IsRTL()) {
        ImGui::SetCursorPosX(m.textX);
        if (m.singleLine) ImGui::AlignTextToFramePadding();
        RenderSliderLabel(label);

        if (m.singleLine) {
            ImGui::SameLine();
        }
        ImGui::SetCursorPosX(m.btnX);
        if (ImGui::Button("\xe2\x9f\xb3##r", ImVec2(m.btnSize, m.btnSize))) {
            *v = default_val;
            changed = true;
            MarkConfigDirty();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Reset: %.2f", default_val);
        }

        ImGui::SameLine();
        ImGui::SetCursorPosX(m.trackX);
        ImGui::SetNextItemWidth(m.trackW);
        if (ImGui::SliderFloat("##s", v, v_min, v_max, format)) {
            changed = true;
        }
        if (changed || ImGui::IsItemDeactivatedAfterEdit()) {
            MarkConfigDirty();
        }
    } else {
        if (!m.singleLine) {
            RenderSliderLabel(label);
        }
        ImGui::SetNextItemWidth(m.trackW);
        changed = ImGui::SliderFloat("##s", v, v_min, v_max, format);
        if (changed || ImGui::IsItemDeactivatedAfterEdit()) {
            MarkConfigDirty();
        }
        ImGui::SameLine(0.0f, m.spacing);
        if (ImGui::Button("\xe2\x9f\xb3##r", ImVec2(m.btnSize, m.btnSize))) {
            *v = default_val;
            changed = true;
            MarkConfigDirty();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Reset: %.2f", default_val);
        }
        if (m.singleLine) {
            ImGui::SameLine(0.0f, m.spacing);
            ImGui::AlignTextToFramePadding();
            RenderSliderLabel(label);
        }
    }

    ImGui::PopID();
    return changed;
}

static inline bool SliderIntSaved(const char* label, int* v, int v_min, int v_max, int default_val = 1) {
    ImGui::PushID(label);
    SliderLayoutMetrics m = ComputeSliderLayout(label);
    bool changed = false;

    if (IsRTL()) {
        ImGui::SetCursorPosX(m.textX);
        if (m.singleLine) ImGui::AlignTextToFramePadding();
        RenderSliderLabel(label);

        if (m.singleLine) {
            ImGui::SameLine();
        }
        ImGui::SetCursorPosX(m.btnX);
        if (ImGui::Button("\xe2\x9f\xb3##r", ImVec2(m.btnSize, m.btnSize))) {
            *v = default_val;
            changed = true;
            MarkConfigDirty();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Reset: %d", default_val);
        }

        ImGui::SameLine();
        ImGui::SetCursorPosX(m.trackX);
        ImGui::SetNextItemWidth(m.trackW);
        if (ImGui::SliderInt("##s", v, v_min, v_max)) {
            changed = true;
        }
        if (changed || ImGui::IsItemDeactivatedAfterEdit()) {
            MarkConfigDirty();
        }
    } else {
        if (!m.singleLine) {
            RenderSliderLabel(label);
        }
        ImGui::SetNextItemWidth(m.trackW);
        changed = ImGui::SliderInt("##s", v, v_min, v_max);
        if (changed || ImGui::IsItemDeactivatedAfterEdit()) {
            MarkConfigDirty();
        }
        ImGui::SameLine(0.0f, m.spacing);
        if (ImGui::Button("\xe2\x9f\xb3##r", ImVec2(m.btnSize, m.btnSize))) {
            *v = default_val;
            changed = true;
            MarkConfigDirty();
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Reset: %d", default_val);
        }
        if (m.singleLine) {
            ImGui::SameLine(0.0f, m.spacing);
            ImGui::AlignTextToFramePadding();
            RenderSliderLabel(label);
        }
    }

    ImGui::PopID();
    return changed;
}

static inline bool BeginGrid(const char* id, int cols) {
    return ImGui::BeginTable(id, cols,
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX | ImGuiTableFlags_NoSavedSettings);
}

static inline void GridCell(int logicalCol, int totalCols) {
    if (logicalCol == 0) ImGui::TableNextRow();
    int physCol = IsRTL() ? (totalCols - 1 - logicalCol) : logicalCol;
    ImGui::TableSetColumnIndex(physCol);
}

static inline bool DrawLabeledCombo(const char* id, const char* labelKey, int* idx, const char* const items[], int count, float comboW) {
    float startX = ImGui::GetCursorPosX();
    float availW = ImGui::GetContentRegionAvail().x;
    float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
    std::string rawLbl = TR_RAW(labelKey);
    std::string shapedColon = IsRTL() ? ShapeDynamic(rawLbl + ":") : (rawLbl + ":");
    ImVec2 lblSize = ImGui::CalcTextSize(shapedColon.c_str());
    bool changed = false;

    if (IsRTL()) {
        float rightX = startX + availW;
        float w = (comboW < availW) ? comboW : (availW * 0.5f);
        float comboX = rightX - w;
        float textX = comboX - spacing - lblSize.x;
        if (textX < startX) textX = startX;
        ImGui::SetCursorPosX(textX);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(shapedColon.c_str());
        ImGui::SameLine();
        ImGui::SetCursorPosX(comboX);
        ImGui::SetNextItemWidth(w);
        changed = ImGui::Combo(id, idx, items, count);
    } else {
        float scale = (g_config.uiScale > 0.5f) ? g_config.uiScale : 1.0f;
        float comboX = startX + 200.0f * scale;
        if (comboX < startX + lblSize.x + spacing) comboX = startX + lblSize.x + spacing;
        if (comboX + comboW > startX + availW) comboX = startX + availW - comboW;
        if (comboX < startX) comboX = startX;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(shapedColon.c_str());
        ImGui::SameLine();
        ImGui::SetCursorPosX(comboX);
        ImGui::SetNextItemWidth(comboW);
        changed = ImGui::Combo(id, idx, items, count);
    }
    return changed;
}

static inline void DrawEconomyResourceGrid(const char* idPrefix) {
    char id1[48], id2[48];
    snprintf(id1, sizeof(id1), "%s_1", idPrefix);
    snprintf(id2, sizeof(id2), "%s_2", idPrefix);
    if (BeginGrid(id1, 3)) {
        GridCell(0, 3); if (ImGui::Button(TR("BTN_DROP_10_C"),  ImVec2(-FLT_MIN, 32))) AddCoins(10);
        GridCell(1, 3); if (ImGui::Button(TR("BTN_DROP_50_C"),  ImVec2(-FLT_MIN, 32))) AddCoins(50);
        GridCell(2, 3); if (ImGui::Button(TR("BTN_ADD_5_GEMS"), ImVec2(-FLT_MIN, 32))) AddGems(5);
        ImGui::EndTable();
    }
    if (BeginGrid(id2, 3)) {
        GridCell(0, 3); if (ImGui::Button(TR("BTN_FILL_WALLET"), ImVec2(-FLT_MIN, 32))) FillWallet();
        GridCell(1, 3); if (ImGui::Button(TR("BTN_CLEAR_BAG"),   ImVec2(-FLT_MIN, 32))) ClearPlayerBag();
        GridCell(2, 3); if (ImGui::Button(TR("BTN_CLEAR_COINS"), ImVec2(-FLT_MIN, 32))) ClearCoins();
        ImGui::EndTable();
    }
}

// Responsive SameLine that wraps to next line if insufficient horizontal space
static inline void ResponsiveSameLine(float nextItemWidth) {
    float avail = ImGui::GetContentRegionAvail().x;
    if (avail >= nextItemWidth + ImGui::GetStyle().ItemSpacing.x + 4.0f) {
        ImGui::SameLine();
    }
}

static void DrawTabHeadline(const char* title, const char* subtitle) {
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    float availW = ImGui::GetContentRegionAvail().x;
    float lineH = ImGui::GetTextLineHeight();
    float cardH = std::max(50.0f, lineH * 2.0f + 16.0f);
    ImVec2 p1 = ImVec2(p0.x + availW, p0.y + cardH);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    // Royal gradient background plate
    drawList->AddRectFilledMultiColor(
        p0, p1,
        IM_COL32(38, 28, 16, 235), // top-left
        IM_COL32(22, 16, 10, 235), // top-right
        IM_COL32(18, 14,  8, 245), // bot-right
        IM_COL32(32, 24, 14, 245)  // bot-left
    );
    // Subtle gold border
    drawList->AddRect(p0, p1, IM_COL32(140, 105, 45, 170), 4.0f, 0, 1.0f);
    if (IsRTL()) {
        // Right decorative gold accent bar
        drawList->AddRectFilled(ImVec2(p1.x - 4.0f, p0.y), p1, IM_COL32(245, 195, 45, 255), 4.0f, ImDrawFlags_RoundCornersRight);

        float titleW = ImGui::CalcTextSize(title).x;
        float subW = ImGui::CalcTextSize(subtitle).x;
        float maxTextW = std::max(titleW, subW);

        // Diamond emblem on the left edge if there is room
        if (availW > 250.0f && (p1.x - 14.0f - maxTextW) > (p0.x + 34.0f)) {
            float diamondX = p0.x + 20.0f;
            float diamondY = p0.y + cardH * 0.5f;
            drawList->AddQuadFilled(
                ImVec2(diamondX, diamondY - 6.0f),
                ImVec2(diamondX + 6.0f, diamondY),
                ImVec2(diamondX, diamondY + 6.0f),
                ImVec2(diamondX - 6.0f, diamondY),
                IM_COL32(245, 195, 45, 190)
            );
        }

        // Title & Subtitle text right-aligned
        float titleX = std::max(p0.x + 10.0f, p1.x - 14.0f - titleW);
        float subX = std::max(p0.x + 10.0f, p1.x - 14.0f - subW);
        ImGui::SetCursorScreenPos(ImVec2(titleX, p0.y + 6.0f));
        ImGui::TextColored(ImVec4(0.98f, 0.82f, 0.25f, 1.0f), "%s", title);
        ImGui::SetCursorScreenPos(ImVec2(subX, p0.y + 6.0f + lineH + 4.0f));
        ImGui::TextColored(ImVec4(0.72f, 0.65f, 0.52f, 1.0f), "%s", subtitle);
    } else {
        // Left decorative gold accent bar
        drawList->AddRectFilled(p0, ImVec2(p0.x + 4.0f, p1.y), IM_COL32(245, 195, 45, 255), 4.0f, ImDrawFlags_RoundCornersLeft);

        // Diamond emblem on the right edge
        if (availW > 250.0f) {
            float diamondX = p1.x - 20.0f;
            float diamondY = p0.y + cardH * 0.5f;
            drawList->AddQuadFilled(
                ImVec2(diamondX, diamondY - 6.0f),
                ImVec2(diamondX + 6.0f, diamondY),
                ImVec2(diamondX, diamondY + 6.0f),
                ImVec2(diamondX - 6.0f, diamondY),
                IM_COL32(245, 195, 45, 190)
            );
        }

        // Title & Subtitle text inside banner
        ImGui::SetCursorScreenPos(ImVec2(p0.x + 14.0f, p0.y + 6.0f));
        ImGui::TextColored(ImVec4(0.98f, 0.82f, 0.25f, 1.0f), "%s", title);
        ImGui::SetCursorScreenPos(ImVec2(p0.x + 14.0f, p0.y + 6.0f + lineH + 4.0f));
        ImGui::TextColored(ImVec4(0.72f, 0.65f, 0.52f, 1.0f), "%s", subtitle);
    }

    ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y + 10.0f));
}

static void DrawSectionHeader(const char* title) {
    ImGui::Spacing();
    ImGui::Spacing();
    ImVec2 p = ImGui::GetCursorScreenPos();
    float availW = ImGui::GetContentRegionAvail().x;

    char titleBuf[256];
    snprintf(titleBuf, sizeof(titleBuf), "◆  %s  ◆", title);

    if (IsRTL()) {
        float textW = ImGui::CalcTextSize(titleBuf).x;
        if (availW > textW) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availW - textW));
        }
    }
    // Title with decorative diamonds
    ImGui::TextColored(ImVec4(0.96f, 0.78f, 0.22f, 1.0f), "%s", titleBuf);

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    float lineY = ImGui::GetCursorScreenPos().y + 2.0f;
    float goldLen = availW > 160.0f ? 140.0f : (availW * 0.5f);

    if (IsRTL()) {
        ImVec2 pRight = ImVec2(p.x + availW, lineY);
        ImVec2 pMid   = ImVec2(p.x + availW - goldLen, lineY);
        ImVec2 pLeft  = ImVec2(p.x, lineY);
        drawList->AddLine(pRight, pMid, IM_COL32(245, 195, 45, 230), 2.0f);
        drawList->AddLine(pMid, pLeft, IM_COL32(90, 70, 45, 110), 1.0f);
    } else {
        ImVec2 pLeft = ImVec2(p.x, lineY);
        ImVec2 pMid   = ImVec2(p.x + goldLen, lineY);
        ImVec2 pRight = ImVec2(p.x + availW, lineY);
        drawList->AddLine(pLeft, pMid, IM_COL32(245, 195, 45, 230), 2.0f);
        drawList->AddLine(pMid, pRight, IM_COL32(90, 70, 45, 110), 1.0f);
    }

    ImGui::Spacing();
}

static void DrawUnitButton(const char* labelKey, const char* unitTag, ImVec2 size) {
    bool avail = IsUnitAvailable(unitTag);
    if (!avail) ImGui::BeginDisabled(true);
    if (ImGui::Button(TR(labelKey), size)) {
        SpawnUnit(unitTag, g_config.spawnUnitCount, g_config.spawnAtCampfire);
    }
    if (!avail) {
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", TR("TIP_NOT_AVAIL"));
        }
    }
}

static void DrawHermitButton(const char* labelKey, const char* hermitName, ImVec2 size) {
    bool avail = IsHermitAvailable(hermitName);
    if (!avail) ImGui::BeginDisabled(true);
    if (ImGui::Button(TR(labelKey), size)) {
        SpawnHermit(hermitName);
    }
    if (!avail) {
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", TR("TIP_NOT_AVAIL"));
        }
    }
}

static void DrawMountButton(const char* labelKey, const char* mountName, ImVec2 size) {
    bool exists = IsMountAlreadySpawned(mountName);
    if (exists) ImGui::BeginDisabled(true);
    if (ImGui::Button(TR(labelKey), size)) {
        SpawnMount(mountName);
    }
    if (exists) {
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
            ImGui::SetTooltip("%s", TR("TIP_MOUNT_EXISTS"));
        }
    }
}

void RenderModMenu() {
    ImFont* activeFont = g_config.boldFont ? g_fontDefaultBold : g_fontDefault;
    if (GetLanguage() == Lang::Korean) {
        activeFont = g_config.boldFont ? g_fontKoreanBold : g_fontKorean;
    } else if (GetLanguage() == Lang::Chinese) {
        activeFont = g_config.boldFont ? g_fontChineseBold : g_fontChinese;
    }
    if (!activeFont) activeFont = g_fontDefault;

    float scale = (g_config.uiScale < 0.75f || g_config.uiScale > 3.0f) ? 1.0f : g_config.uiScale;
    float fontScale = (g_config.fontScale < 0.5f || g_config.fontScale > 3.0f) ? 1.0f : g_config.fontScale;
    ImGuiIO& io = ImGui::GetIO();
    // Apply global font scale only when it changes to avoid per-frame ImGui state corruption
    // that causes "Must call EndChild() and not End()" assertions.
    static float s_appliedFontGlobalScale = 0.0f;
    float desiredFontGlobalScale = scale * fontScale;
    if (desiredFontGlobalScale != s_appliedFontGlobalScale) {
        io.FontGlobalScale = desiredFontGlobalScale;
        s_appliedFontGlobalScale = desiredFontGlobalScale;
    }

    ImGui::PushFont(activeFont);

    float baseW = 920.0f * scale;
    float baseH = 680.0f * scale;

    static float s_appliedScale = 1.0f;
    if (fabsf(scale - s_appliedScale) > 0.02f) {
        ImGui::SetNextWindowSize(ImVec2(baseW, baseH), ImGuiCond_Always);
        s_appliedScale = scale;
    } else {
        ImGui::SetNextWindowSize(ImVec2(baseW, baseH), ImGuiCond_FirstUseEver);
    }
    ImGui::SetNextWindowSizeConstraints(ImVec2(680.0f * scale, 480.0f * scale), ImVec2(io.DisplaySize.x, io.DisplaySize.y));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;
    if (ImGui::Begin("Kingdom Enhanced ##MainWindow", nullptr, flags)) {

        // ── Window Header ───────────────────────────────────────────────
        float hdrMinX = ImGui::GetWindowContentRegionMin().x;
        float hdrMaxX = ImGui::GetWindowContentRegionMax().x;
        float winWidth = hdrMaxX - hdrMinX;
        const char* credits = "by Zaykus  |  Thanks to Abevol";
        UpdateInfo hdrUpd = GetUpdateInfoCopy();
        bool showHdrUpd = (hdrUpd.state == UpdateState::UpdateAvailable);
        std::string hdrUpdText = showHdrUpd ? TR_FMT("BTN_HDR_UPDATE_FMT", hdrUpd.latestTag.c_str()) : "";
        auto DrawHdrUpdPill = [&]() {
            if (!showHdrUpd) return;
            ImVec4 bg = ImVec4(0.55f, 0.40f, 0.12f, 0.95f);
            ImVec4 bd = ImVec4(0.98f, 0.82f, 0.28f, 1.0f);
            ImGui::PushStyleColor(ImGuiCol_Button, bg);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(bg.x + 0.10f, bg.y + 0.10f, bg.z + 0.05f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Border, bd);
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.96f, 0.82f, 1.0f));
            if (ImGui::SmallButton(hdrUpdText.c_str())) {
                s_activeTab = TAB_IDX_SETTINGS;
            }
            ImGui::PopStyleColor(4);
        };

        const char* hdrVerStr = KE_DISPLAY_VERSION;
        if (IsRTL()) {
            float creditsW = ImGui::CalcTextSize(credits).x;
            float titleW = ImGui::CalcTextSize("KINGDOM ENHANCED").x;
            float verW = ImGui::CalcTextSize(hdrVerStr).x;
            float pillW = showHdrUpd ? (ImGui::CalcTextSize(hdrUpdText.c_str()).x + 24.0f * scale) : 0.0f;
            float spacing = ImGui::GetStyle().ItemSpacing.x;
            if (winWidth > (creditsW + titleW + verW + pillW + 48.0f * scale)) {
                ImGui::SetCursorPosX(hdrMinX);
                ImGui::TextColored(ImVec4(0.55f, 0.50f, 0.40f, 1.0f), "%s", credits);
                ImGui::SameLine();
            }
            if (showHdrUpd) {
                DrawHdrUpdPill();
                ImGui::SameLine();
            }
            float rightTitleX = hdrMaxX - verW - spacing - titleW;
            if (rightTitleX < hdrMinX) rightTitleX = hdrMinX;
            ImGui::SetCursorPosX(rightTitleX);
            ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.15f, 1.0f), "KINGDOM ENHANCED");
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.60f, 0.55f, 0.45f, 1.0f), "%s", hdrVerStr);
        } else {
            float creditsW = ImGui::CalcTextSize(credits).x;
            float titleW = ImGui::CalcTextSize("KINGDOM ENHANCED").x;
            float verW = ImGui::CalcTextSize(hdrVerStr).x;
            float pillW = showHdrUpd ? (ImGui::CalcTextSize(hdrUpdText.c_str()).x + 24.0f * scale) : 0.0f;
            ImGui::TextColored(ImVec4(0.94f, 0.75f, 0.15f, 1.0f), "KINGDOM ENHANCED");
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(0.60f, 0.55f, 0.45f, 1.0f), "%s", hdrVerStr);
            if (showHdrUpd) {
                ImGui::SameLine();
                DrawHdrUpdPill();
            }

            if (winWidth > (creditsW + titleW + verW + pillW + 48.0f * scale)) {
                ImGui::SameLine();
                ImGui::SetCursorPosX(hdrMaxX - creditsW);
                ImGui::TextColored(ImVec4(0.55f, 0.50f, 0.40f, 1.0f), "%s", credits);
            }
        }
        ImGui::Separator();
        ImGui::Spacing();

        // ── Main Body: Left Sidebar + Right Content Area ────────────────
        float sidebarWidth = 150.0f * scale;

                // 1. SIDEBAR LAMBDA
        auto RenderSidebar = [&]() {
        ImGui::BeginChild("MenuSidebar", ImVec2(sidebarWidth, 0), true);
        ImGui::Spacing();

        const char* tabKeys[] = {
            "TAB_PLAYER",
            "TAB_ECONOMY",
            "TAB_ARMY",
            "TAB_KINGDOM",
            "TAB_SPAWNER",
            "TAB_HARD",
            "TAB_MONITOR",
#if KE_ENABLE_MUSIC_HUB
            "TAB_MUSIC",
#endif
            "TAB_SETTINGS",
            "TAB_LOGS"
        };

        for (int i = 0; i < TAB_COUNT; i++) {
            bool isActive = (s_activeTab == i);
            if (isActive) {
                ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.28f, 0.21f, 0.12f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.32f, 0.24f, 0.14f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.36f, 0.27f, 0.16f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text,          ImVec4(0.98f, 0.82f, 0.25f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Border,        ImVec4(0.94f, 0.75f, 0.15f, 0.80f));
            } else {
                ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.12f, 0.095f, 0.065f, 0.85f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.20f, 0.15f, 0.09f, 0.95f));
                ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.24f, 0.18f, 0.11f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Text,          ImVec4(0.68f, 0.62f, 0.52f, 1.00f));
                ImGui::PushStyleColor(ImGuiCol_Border,        ImVec4(0.35f, 0.27f, 0.16f, 0.40f));
            }

            ImVec2 btnP0 = ImGui::GetCursorScreenPos();
            if (ImGui::Button(TR(tabKeys[i]), ImVec2(sidebarWidth - 16.0f, 36.0f))) {
                s_activeTab = i;
            }
            if (isActive) {
                ImDrawList* dl = ImGui::GetWindowDrawList();
                if (IsRTL()) {
                    dl->AddRectFilled(ImVec2(btnP0.x + sidebarWidth - 19.0f, btnP0.y), ImVec2(btnP0.x + sidebarWidth - 16.0f, btnP0.y + 36.0f), IM_COL32(245, 195, 45, 255), 2.0f, ImDrawFlags_RoundCornersRight);
                } else {
                    dl->AddRectFilled(btnP0, ImVec2(btnP0.x + 3.0f, btnP0.y + 36.0f), IM_COL32(245, 195, 45, 255), 2.0f, ImDrawFlags_RoundCornersLeft);
                }
            }
            ImGui::PopStyleColor(5);
            ImGui::Spacing();
        }

        // Sidebar Footer
        float sideH = ImGui::GetWindowHeight();
        if (sideH > 150.0f) {
            ImGui::SetCursorPosY(sideH - 36.0f);
            ImGui::Separator();
            DrawAlignedText(ImVec4(0.50f, 0.45f, 0.38f, 1.0f), TR("FOOT_F1_TOGGLE"));
        }
        ImGui::EndChild();

        
        };

        // 2. CONTENT AREA LAMBDA
        auto RenderContent = [&](float childW) {
        ImGui::BeginChild("MenuContent", ImVec2(childW, 0), true);

        // ── TAB 0: PLAYER ────────────────────────────────────────────────
        if (s_activeTab == TAB_IDX_PLAYER) {
            DrawTabHeadline(TR("HL_TAB_PLAYER"), TR("SUB_TAB_PLAYER"));

            DrawSectionHeader(TR("SEC_INVINCIBLE"));
            if (BeginGrid("PlayerSurv", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_GOD_MODE"), &g_config.godMode)) {
                    SaveConfig();
                    ToastToggle("CHK_GOD_MODE", g_config.godMode);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_INF_STAMINA"), &g_config.infiniteStamina)) {
                    LogAction("Cheat", LogType::Action, "Infinite Stamina toggled %s", g_config.infiniteStamina ? "ON" : "OFF");
                    ToastToggle("CHK_INF_STAMINA", g_config.infiniteStamina);
                    SaveConfig();
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_NO_TOOL_CD"), &g_config.noToolCooldowns)) {
                    LogAction("Cheat", LogType::Action, "No Tool Cooldowns %s", g_config.noToolCooldowns ? "ON" : "OFF");
                    ToastToggle("CHK_NO_TOOL_CD", g_config.noToolCooldowns);
                    SaveConfig();
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_MOUNT_NO_CD"), &g_config.mountNoCooldown)) {
                    LogAction("Cheat", LogType::Action, "Mount Ability No Cooldown %s", g_config.mountNoCooldown ? "ON" : "OFF");
                    ToastToggle("CHK_MOUNT_NO_CD", g_config.mountNoCooldown);
                    SaveConfig();
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_CHARGE_DMG"), &g_config.chargeDmgBoost)) {
                    SaveConfig();
                    ToastToggle("CHK_CHARGE_DMG", g_config.chargeDmgBoost);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_AUTO_FEED_MOUNT"), &g_config.autoFeedMount)) {
                    SaveConfig();
                    ToastToggle("CHK_AUTO_FEED_MOUNT", g_config.autoFeedMount);
                }
                ImGui::EndTable();
            }
            SliderFloatSaved(TR("SLD_AURA_DUR"), &g_config.buffAuraDuration, 1.0f, 10.0f, "%.1fx");

            DrawSectionHeader(TR("SEC_MOVEMENT"));
            SliderFloatSaved(TR("SLD_TRAVEL_SPEED"), &g_config.speedMultiplier, 0.5f, 10.0f, "%.1fx", 1.0f);
            SliderFloatSaved(TR("SLD_GAME_SPEED"), &g_config.gameSpeed, 0.25f, 3.0f, "%.2fx", 1.0f);
            SliderFloatSaved(TR("SLD_PLAYER_SCALE"), &g_config.playerSize, 0.2f, 3.0f, "%.2fx", 1.0f);
            if (CheckboxSaved(TR("CHK_AUTO_GALLOP"), &g_config.autoGallop)) {
                LogAction("Movement", LogType::Action, "Auto-Gallop While Moving %s", g_config.autoGallop ? "ON" : "OFF");
                ToastToggle("CHK_AUTO_GALLOP", g_config.autoGallop);
                SaveConfig();
            }

            DrawSectionHeader(TR("SEC_QUICK_TELEPORT"));
            if (BeginGrid("QuickTeleportGrid", 2)) {
                GridCell(0, 2);
                if (ImGui::Button(TR("BTN_TP_CAMPFIRE"), ImVec2(-FLT_MIN, 30.0f * scale))) {
                    TeleportToCampfire();
                }
                GridCell(1, 2);
                if (ImGui::Button(TR("BTN_TP_FARMLAND"), ImVec2(-FLT_MIN, 30.0f * scale))) {
                    TeleportToNextFarmland();
                }
                GridCell(0, 2);
                if (ImGui::Button(TR("BTN_TP_LEFT_WALL"), ImVec2(-FLT_MIN, 30.0f * scale))) {
                    TeleportToLeftWall();
                }
                GridCell(1, 2);
                if (ImGui::Button(TR("BTN_TP_RIGHT_WALL"), ImVec2(-FLT_MIN, 30.0f * scale))) {
                    TeleportToRightWall();
                }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_DIVINE_WEAPONS"));
            DrawAlignedText(ImVec4(0.85f, 0.75f, 0.50f, 1.0f), TR("TXT_WEAPONS_HINT"));

            int curWeapon = GetCurrentSpecialWeapon();
            int activeBiome = GetActiveBiomeIndex(); // 3/4=Norse Lands, 5=Call of Olympus, 6=Pharaoh Lands
            float contentW = ImGui::GetWindowContentRegionMax().x - ImGui::GetWindowContentRegionMin().x;
            float wBtnW = (contentW - 24.0f) / 3.0f;
            if (wBtnW < 140.0f) wBtnW = 140.0f;

            auto WeaponButton = [&](const char* label, int wType) {
                bool isSelected = (curWeapon == wType);
                bool isNorse = (wType >= 1 && wType <= 4);
                bool isOlympus = (wType >= 5 && wType <= 8);
                bool isEgypt = (wType >= 9 && wType <= 12);
                bool isAvailable = (wType == 0) ||
                                   (isNorse && (activeBiome == 3 || activeBiome == 4)) ||
                                   (isOlympus && activeBiome == 5) ||
                                   (isEgypt && activeBiome == 6);

                if (!isAvailable) {
                    ImGui::BeginDisabled(true);
                }

                if (isSelected) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.60f, 0.45f, 0.15f, 0.95f));
                    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.85f, 0.35f, 1.0f));
                }
                if (ImGui::Button(label, ImVec2(wBtnW, 32))) {
                    EquipSpecialWeapon(wType);
                }
                if (isSelected) {
                    ImGui::PopStyleColor(2);
                }

                if (!isAvailable) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        const char* dlcName = isNorse ? "Norse Lands" : (isOlympus ? "Call of Olympus" : "Pharaoh Lands");
                        ImGui::SetTooltip("%s (%s)", TR("TIP_NOT_AVAIL"), dlcName);
                    }
                }
            };

            // Row 1: Olympus artifacts
            WeaponButton(TR("WEAPON_ARTEMIS"), 7);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_HEPHAESTUS"), 5);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_MEDUSA"), 8);

            // Row 2: Hermes & Norse artifacts
            WeaponButton(TR("WEAPON_HERMES"), 6);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_THOR"), 1);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_HEL"), 2);

            // Row 3: Norse & Pharaoh artifacts
            WeaponButton(TR("WEAPON_HEIMDALL"), 3);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_LOKI"), 4);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_RA"), 9);

            // Row 4: Pharaoh Lands artifacts
            WeaponButton(TR("WEAPON_BOOK_DEAD"), 10);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_ANUBIS"), 11);
            ImGui::SameLine();
            WeaponButton(TR("WEAPON_KHONSU"), 12);

            // Row 5: Unequip
            WeaponButton(TR("WEAPON_UNEQUIP"), 0);

            ImGui::Spacing();
            if (curWeapon > 0) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f, 0.55f, 0.30f, 0.95f));
                ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.65f, 0.35f, 1.0f));
                if (ImGui::Button(TR("BTN_TRIGGER_SPECIAL_WEAPON"), ImVec2(-1, 34))) {
                    QueueAction([]() { TriggerSpecialWeapon(); });
                }
                ImGui::PopStyleColor(2);
            }

            ImGui::Spacing();
            DrawAlignedText(ImVec4(0.70f, 0.80f, 0.95f, 1.0f), TR("SEC_ARTEMIS"));
            int prevArtemisCount = g_config.artemisArrowCount;
            float prevArtemisRange = g_config.artemisRange;
            float prevArtemisDmg = g_config.artemisDamage;
            SliderIntSaved  (TR("SLD_ARTEMIS_COUNT"), &g_config.artemisArrowCount, 1, 50, 10);
            SliderFloatSaved(TR("SLD_ARTEMIS_RANGE"), &g_config.artemisRange,     0.5f, 5.0f, "%.1fx", 1.0f);
            SliderFloatSaved(TR("SLD_ARTEMIS_DMG"),   &g_config.artemisDamage,    0.5f, 5.0f, "%.1fx", 1.0f);
            if (g_config.artemisArrowCount != prevArtemisCount || g_config.artemisRange != prevArtemisRange || g_config.artemisDamage != prevArtemisDmg) {
                ReapplySpecialWeaponSettings();
            }

            ImGui::Spacing();
            DrawAlignedText(ImVec4(0.95f, 0.80f, 0.30f, 1.0f), TR("SEC_THOR"));
            int prevThorStrikes = g_config.thorStrikes;
            float prevThorRange = g_config.thorRange;
            float prevThorDmg = g_config.thorDamage;
            float prevThorCooldown = g_config.thorCooldown;
            SliderIntSaved  (TR("SLD_THOR_STRIKES"),  &g_config.thorStrikes,  1, 50, 5);
            SliderFloatSaved(TR("SLD_THOR_RANGE"),    &g_config.thorRange,    0.5f, 5.0f, "%.1fx", 1.0f);
            SliderFloatSaved(TR("SLD_THOR_DMG"),      &g_config.thorDamage,   0.5f, 5.0f, "%.1fx", 1.0f);
            SliderFloatSaved(TR("SLD_THOR_COOLDOWN"), &g_config.thorCooldown, 0.1f, 1.0f, "%.2fx", 1.0f);
            if (g_config.thorStrikes != prevThorStrikes || g_config.thorRange != prevThorRange || 
                g_config.thorDamage != prevThorDmg || g_config.thorCooldown != prevThorCooldown) {
                RefreshThorSettings();
            }

            ImGui::Spacing();
            DrawAlignedText(ImVec4(1.00f, 0.72f, 0.22f, 1.0f), TR("SEC_RA"));
            int prevRaBeams = g_config.raBeams;
            float prevRaRange = g_config.raRange;
            float prevRaDmg = g_config.raDamage;
            float prevRaCooldown = g_config.raCooldown;
            SliderIntSaved  (TR("SLD_RA_BEAMS"),    &g_config.raBeams,    1, 50, 8);
            SliderFloatSaved(TR("SLD_RA_RANGE"),    &g_config.raRange,    0.5f, 5.0f, "%.1fx", 1.0f);
            SliderFloatSaved(TR("SLD_RA_DMG"),      &g_config.raDamage,   0.5f, 5.0f, "%.1fx", 1.0f);
            SliderFloatSaved(TR("SLD_RA_COOLDOWN"), &g_config.raCooldown, 0.1f, 1.0f, "%.2fx", 1.0f);
            if (g_config.raBeams != prevRaBeams || g_config.raRange != prevRaRange ||
                g_config.raDamage != prevRaDmg || g_config.raCooldown != prevRaCooldown) {
                RefreshRaSettings();
            }
        }

        // ── TAB 1: ECONOMY ───────────────────────────────────────────────
        else if (s_activeTab == TAB_IDX_ECONOMY) {
            DrawTabHeadline(TR("HL_TAB_ECONOMY"), TR("SUB_TAB_ECONOMY"));

            DrawSectionHeader(TR("SEC_ESSENTIALS"));
            DrawEconomyResourceGrid("EconEss");

            DrawSectionHeader(TR("SEC_ECONOMY"));
            if (BeginGrid("EconBag", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_BIG_BAG"), &g_config.bigBag)) {
                    SaveConfig();
                    ToastToggle("CHK_BIG_BAG", g_config.bigBag);
                    QueueAction([]() { RefreshWalletCapacity(); });
                }
                GridCell(1, 2);
                if (g_config.bigBag) {
                    const char* capItems[] = { "100", "250", "500", "1000" };
                    int currentIdx = 0;
                    if (g_config.bigBagCapacity == 250) currentIdx = 1;
                    else if (g_config.bigBagCapacity == 500) currentIdx = 2;
                    else if (g_config.bigBagCapacity == 1000) currentIdx = 3;
                    if (DrawLabeledCombo("##BagCap", "LBL_BAG_CAPACITY", &currentIdx, capItems, 4, 110.0f * scale)) {
                        int caps[] = { 100, 250, 500, 1000 };
                        g_config.bigBagCapacity = caps[currentIdx];
                        SaveConfig();
                        QueueAction([]() { RefreshWalletCapacity(); });
                    }
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_ONE_COIN_EVERYTHING"), &g_config.oneCoinEverything)) {
                    LogAction("Cheat", LogType::Action, "1 Coin Everything %s", g_config.oneCoinEverything ? "ON" : "OFF");
                    ToastToggle("CHK_ONE_COIN_EVERYTHING", g_config.oneCoinEverything);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_BUOYANT"), &g_config.coinsStayDry)) {
                    SaveConfig();
                    ToastToggle("CHK_BUOYANT", g_config.coinsStayDry);
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_FARM_OUTPUT"), &g_config.farmOutputBoost)) {
                    SaveConfig();
                    ToastToggle("CHK_FARM_OUTPUT", g_config.farmOutputBoost);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_AUTO_PAY_SHRINES"), &g_config.autoPayShrines)) {
                    SaveConfig();
                    ToastToggle("CHK_AUTO_PAY_SHRINES", g_config.autoPayShrines);
                }
                ImGui::EndTable();
            }
            ImGui::Spacing();
            SliderFloatSaved(TR("SLD_COIN_INCOME"), &g_config.coinIncomeMult, 0.5f, 4.0f, "%.2fx", 1.0f);
            SliderFloatSaved(TR("SLD_BAG_DROP"),    &g_config.bagDropMult, 0.5f, 4.0f, "%.2fx", 1.0f);

            DrawSectionHeader(TR("SEC_BANKER_VAULT"));
            // Query bank state directly (not from snapshot) to avoid 250ms staleness lag
            // that made the bank always show as locked right after castle upgrade.
            bool bankUnlocked = IsBankUnlocked();
            MonitorSnapshot snap = GetMonitorSnapshotCopy();
            if (!bankUnlocked) {
                DrawAlignedText(ImVec4(0.85f, 0.45f, 0.45f, 1.0f), TR("LBL_BANK_LOCKED"));
            } else {
                std::string bankStr = TR_FMT("LBL_BANK_COINS_FMT", TR_RAW("LBL_BANK_BALANCE"), snap.bankCoins);
                DrawAlignedText(ImVec4(0.95f, 0.80f, 0.35f, 1.0f), bankStr.c_str());
            }
            ImGui::Spacing();
            if (!bankUnlocked) ImGui::BeginDisabled();
            if (BeginGrid("BankBtns", 3)) {
                GridCell(0, 3); if (ImGui::Button(TR("BTN_BANK_DEPOSIT"),  ImVec2(-FLT_MIN, 32))) DepositToBankVault(10);
                GridCell(1, 3); if (ImGui::Button(TR("BTN_BANK_WITHDRAW"), ImVec2(-FLT_MIN, 32))) WithdrawFromBankVault(10);
                GridCell(2, 3); if (ImGui::Button(TR("BTN_SWEEP_COINS"),   ImVec2(-FLT_MIN, 32))) SweepGroundCoinsToBank(false);
                ImGui::EndTable();
            }

            if (BeginGrid("BankChks", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_AUTO_BANK_OVERFLOW"), &g_config.autoBankOverflow)) {
                    SaveConfig();
                    ToastToggle("CHK_AUTO_BANK_OVERFLOW", g_config.autoBankOverflow);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_AUTO_SWEEP_COINS"), &g_config.autoSweepCoinsToBank)) {
                    SaveConfig();
                    ToastToggle("CHK_AUTO_SWEEP_COINS", g_config.autoSweepCoinsToBank);
                }
                ImGui::EndTable();
            }
            if (!bankUnlocked) ImGui::EndDisabled();
        }

        // ── TAB 2: ARMY & SIEGE ──────────────────────────────────────────
        else if (s_activeTab == TAB_IDX_ARMY) {
            DrawTabHeadline(TR("HL_TAB_ARMY"), TR("SUB_TAB_ARMY"));

            DrawSectionHeader(TR("SEC_MILITARY"));
            if (CheckboxSaved(TR("CHK_INVINCIBLE_ARMY"), &g_config.invincibleArmy)) {
                LogAction("Cheat", LogType::Action, "Invincible Army toggled %s", g_config.invincibleArmy ? "ON" : "OFF");
                ToastToggle("CHK_INVINCIBLE_ARMY", g_config.invincibleArmy);
                SaveConfig();
            }
            ImGui::Spacing();
            if (BeginGrid("MilBtns", 4)) {
                GridCell(0, 4); if (ImGui::Button(TR("BTN_KILL_ENEMIES"),     ImVec2(-FLT_MIN, 32))) KillAllEnemies();
                GridCell(1, 4); if (ImGui::Button(TR("BTN_DESTROY_PORTALS"),  ImVec2(-FLT_MIN, 32))) DestroyAllPortals();
                GridCell(2, 4); if (ImGui::Button(TR("BTN_RECRUIT_VAGRANTS"), ImVec2(-FLT_MIN, 32))) RecruitAllVagrants();
                GridCell(3, 4); if (ImGui::Button(TR("BTN_MAX_ARMY"),         ImVec2(-FLT_MIN, 32))) MaxArmy();
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_DROP_TOOLS"));
            int activeBiome = GetActiveBiomeIndex(); // 0=Medieval, 1=Shogun, 2=Deadlands, 3/4=Norse, 5=Olympus, 6=Pharaoh Lands
            bool shieldValid  = (activeBiome == 3 || activeBiome == 4);
            bool pikeValid    = (activeBiome == 0 || activeBiome == 2 || activeBiome == 5 || activeBiome == 6);
            bool katanaValid  = (activeBiome == 1);
            bool javelinValid = (activeBiome == 6);
            bool papyrusValid = (activeBiome == 6);

            if (BeginGrid("ToolBtns1", 3)) {
                GridCell(0, 3); if (ImGui::Button(TR("BTN_DROP_BOW"),    ImVec2(-FLT_MIN, 32))) DropTool("Archer");
                GridCell(1, 3); if (ImGui::Button(TR("BTN_DROP_HAMMER"), ImVec2(-FLT_MIN, 32))) DropTool("Builder");
                GridCell(2, 3); if (ImGui::Button(TR("BTN_DROP_SCYTHE"), ImVec2(-FLT_MIN, 32))) DropTool("Farmer");
                ImGui::EndTable();
            }
            if (BeginGrid("ToolBtns2", 3)) {
                GridCell(0, 3);
                if (!shieldValid) ImGui::BeginDisabled();
                if (ImGui::Button(TR("BTN_DROP_SHIELD"), ImVec2(-FLT_MIN, 32))) DropShield();
                if (!shieldValid) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        ImGui::SetTooltip("%s (Norse Lands)", TR("TIP_NOT_AVAIL"));
                    }
                }
                GridCell(1, 3);
                if (!pikeValid) ImGui::BeginDisabled();
                if (ImGui::Button(TR("BTN_DROP_PIKE"), ImVec2(-FLT_MIN, 32))) DropTool("Pike");
                if (!pikeValid) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        ImGui::SetTooltip("%s (Medieval / Dead Lands / Olympus / Pharaoh)", TR("TIP_NOT_AVAIL"));
                    }
                }
                GridCell(2, 3);
                if (!katanaValid) ImGui::BeginDisabled();
                if (ImGui::Button(TR("BTN_DROP_KATANA"), ImVec2(-FLT_MIN, 32))) DropTool("Katana");
                if (!katanaValid) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        ImGui::SetTooltip("%s (Shogun)", TR("TIP_NOT_AVAIL"));
                    }
                }
                ImGui::EndTable();
            }
            if (BeginGrid("ToolBtns3", 2)) {
                GridCell(0, 2);
                if (!javelinValid) ImGui::BeginDisabled();
                if (ImGui::Button(TR("BTN_DROP_JAVELIN"), ImVec2(-FLT_MIN, 32))) DropTool("Javelin");
                if (!javelinValid) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        ImGui::SetTooltip("%s (Pharaoh Lands)", TR("TIP_NOT_AVAIL"));
                    }
                }
                GridCell(1, 2);
                if (!papyrusValid) ImGui::BeginDisabled();
                if (ImGui::Button(TR("BTN_DROP_PAPYRUS"), ImVec2(-FLT_MIN, 32))) DropTool("Papyrus");
                if (!papyrusValid) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        ImGui::SetTooltip("%s (Pharaoh Lands)", TR("TIP_NOT_AVAIL"));
                    }
                }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_SQUAD_RALLY"));
            if (BeginGrid("SquadBtns", 3)) {
                GridCell(0, 3); if (ImGui::Button(TR("BTN_SQUAD_L2R"), ImVec2(-FLT_MIN, 32))) TransferKnightSquad(-1, 1);
                GridCell(1, 3); if (ImGui::Button(TR("BTN_SQUAD_R2L"), ImVec2(-FLT_MIN, 32))) TransferKnightSquad(1, -1);
                GridCell(2, 3); if (ImGui::Button(TR("BTN_SQUAD_RESET"), ImVec2(-FLT_MIN, 32))) ResetKnightSquadRally();
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_WORLD_BUFF"));
            if (CheckboxSaved(TR("CHK_FIRE_ARROWS"), &g_config.archerFireArrows)) {
                SaveConfig();
                ToastToggle("CHK_FIRE_ARROWS", g_config.archerFireArrows);
            }
            ImGui::Spacing();

            if (CheckboxSaved(TR("CHK_ARCHER_BOOST"), &g_config.archerFireBoost)) {
                SaveConfig();
                ToastToggle("CHK_ARCHER_BOOST", g_config.archerFireBoost);
            }
            if (g_config.archerFireBoost) {
                SliderFloatSaved(TR("SLD_ARCHER_FIRE_RATE"), &g_config.archerFireRate, 1.0f, 5.0f, "%.1fx", 1.6f);
            }

            if (CheckboxSaved(TR("CHK_TOWER_BOOST"), &g_config.towerFireBoost)) {
                SaveConfig();
                ToastToggle("CHK_TOWER_BOOST", g_config.towerFireBoost);
            }
            if (g_config.towerFireBoost) {
                SliderFloatSaved(TR("SLD_TOWER_FIRE_RATE"), &g_config.towerFireRate, 1.0f, 5.0f, "%.1fx", 2.0f);
            }
            ImGui::Spacing();

            if (BeginGrid("ArmyUnitBuffs", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_ELITE_KNIGHTS"), &g_config.eliteKnights)) {
                    SaveConfig();
                    ToastToggle("CHK_ELITE_KNIGHTS", g_config.eliteKnights);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_BERSERKER_RAGE"), &g_config.berserkerRage)) {
                    SaveConfig();
                    ToastToggle("CHK_BERSERKER_RAGE", g_config.berserkerRage);
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_NINJA_SPEED"), &g_config.ninjaSpeedBoost)) {
                    SaveConfig();
                    ToastToggle("CHK_NINJA_SPEED", g_config.ninjaSpeedBoost);
                }
                ImGui::EndTable();
            }
            if (g_config.eliteKnights) {
                SliderIntSaved(TR("SLD_KNIGHT_ARCHERS"), &g_config.knightMaxArchers, 4, 20, 10);
                SliderIntSaved(TR("SLD_KNIGHT_COINS"),   &g_config.knightCoinCapacity, 5, 50, 24);
                SliderIntSaved(TR("SLD_KNIGHT_HP"),      &g_config.knightShieldHp, 5, 50, 24);
            }

            DrawSectionHeader(TR("SEC_SIEGE_WEAPONS"));
            if (CheckboxSaved(TR("CHK_BALLISTA_BOOST"), &g_config.ballistaBoost)) {
                SaveConfig();
                ToastToggle("CHK_BALLISTA_BOOST", g_config.ballistaBoost);
            }
            SliderFloatSaved(TR("SLD_BALLISTA_RELOAD"), &g_config.ballistaReloadMult, 0.001f, 2.0f, "%.3fx");
            SliderFloatSaved(TR("SLD_BALLISTA_SPEED"), &g_config.ballistaFlightMult, 1.0f, 5.0f, "%.1fx");

            ImGui::Spacing();
            if (CheckboxSaved(TR("CHK_CATAPULT_BOOST"), &g_config.catapultBoost)) {
                SaveConfig();
                ToastToggle("CHK_CATAPULT_BOOST", g_config.catapultBoost);
            }
            SliderFloatSaved(TR("SLD_CATAPULT_RELOAD"), &g_config.catapultReloadMult, 0.001f, 2.0f, "%.3fx");
            SliderFloatSaved(TR("SLD_CATAPULT_SPEED"), &g_config.catapultFlightMult, 1.0f, 5.0f, "%.1fx");
            if (CheckboxSaved(TR("CHK_CATAPULT_FIRE_BARRELS"), &g_config.catapultFireBarrels)) {
                LogAction("Catapult", LogType::Action, "Catapult Fire Barrels Mode %s", g_config.catapultFireBarrels ? "ON" : "OFF");
                ToastToggle("CHK_CATAPULT_FIRE_BARRELS", g_config.catapultFireBarrels);
                SaveConfig();
            }
            if (ImGui::Button(TR("BTN_STOCK_FIRE_BARRELS"), ImVec2(240.0f * scale, 30.0f * scale))) {
                StockCatapultBarrels(5);
            }

            DrawSectionHeader(TR("SEC_SPACE_BOULDER"));
            if (IsRTL()) {
                float bW = 240.0f;
                float bAvail = ImGui::GetContentRegionAvail().x;
                if (bAvail > bW) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + bAvail - bW);
            }
            if (ImGui::Button(TR("BTN_LAUNCH_BOULDER"), ImVec2(240, 32))) {
                LaunchBoulder();
            }
            SliderFloatSaved(TR("SLD_SPACE_BOULDER_SPEED"), &g_config.spaceBoulderSpeed, 5.0f, 60.0f, "%.1f");
        }

        // ── TAB 3: KINGDOM & WORLD ───────────────────────────────────────
        else if (s_activeTab == TAB_IDX_KINGDOM) {
            DrawTabHeadline(TR("HL_TAB_KINGDOM"), TR("SUB_TAB_KINGDOM"));

            // SECTION 1: TIME, WEATHER & SEASONS
            DrawSectionHeader(TR("SEC_TIME_SEASON"));
            float contentW = ImGui::GetWindowContentRegionMax().x - ImGui::GetWindowContentRegionMin().x;
            float seasonBtnW = (contentW - 32.0f) / 4.0f;
            if (seasonBtnW < 90.0f) seasonBtnW = 90.0f;

            if (ImGui::Button(TR("SEASON_SPRING"), ImVec2(seasonBtnW, 32))) SetSeason(0);
            ResponsiveSameLine(seasonBtnW);
            if (ImGui::Button(TR("SEASON_SUMMER"), ImVec2(seasonBtnW, 32))) SetSeason(1);
            ResponsiveSameLine(seasonBtnW);
            if (ImGui::Button(TR("SEASON_AUTUMN"), ImVec2(seasonBtnW, 32))) SetSeason(2);
            ResponsiveSameLine(seasonBtnW);
            if (ImGui::Button(TR("SEASON_WINTER"), ImVec2(seasonBtnW, 32))) SetSeason(3);

            ImGui::Spacing();
            if (ImGui::Button(TR("WEATHER_CLEAR"), ImVec2(seasonBtnW, 32))) { SetWeather(1); g_config.clearWeather = true; SaveConfig(); }
            ResponsiveSameLine(seasonBtnW);
            if (ImGui::Button(TR("WEATHER_RAIN"), ImVec2(seasonBtnW, 32))) { SetWeather(2); g_config.clearWeather = false; SaveConfig(); }
            ResponsiveSameLine(seasonBtnW);
            if (ImGui::Button(TR("WEATHER_STORM"), ImVec2(seasonBtnW, 32))) { SetWeather(3); g_config.clearWeather = false; SaveConfig(); }
            ResponsiveSameLine(seasonBtnW);
            if (ImGui::Button(TR("WEATHER_FOG"), ImVec2(seasonBtnW, 32))) { SetWeather(4); g_config.clearWeather = false; SaveConfig(); }

            ImGui::Spacing();
            if (BeginGrid("LabTime", 2)) {
                GridCell(0, 2);
                if (ImGui::Button(TR("BTN_SKIP_PHASE"), ImVec2(-FLT_MIN, 32))) SkipTimePhase();
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_INST_DAY"), &g_config.instantDaySkip)) {
                    SaveConfig();
                    ToastToggle("CHK_INST_DAY", g_config.instantDaySkip);
                }

                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_LOCK_SUMMER"), &g_config.lockSummer)) {
                    SaveConfig();
                    ToastToggle("CHK_LOCK_SUMMER", g_config.lockSummer);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_CLEAR_WEATHER"), &g_config.clearWeather)) {
                    if (g_config.clearWeather) SetWeather(1);
                    SaveConfig();
                    ToastToggle("CHK_CLEAR_WEATHER", g_config.clearWeather);
                }

                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_DISABLE_BLOOD"), &g_config.bloodMoonDisabled)) {
                    SetBloodMoon(g_config.bloodMoonDisabled);
                    SaveConfig();
                    ToastToggle("CHK_DISABLE_BLOOD", g_config.bloodMoonDisabled);
                }
                ImGui::EndTable();
            }
            if (SliderFloatSaved(TR("SLD_DAY_TIME_SCALE"), &g_config.dayTimeScale, 0.10f, 5.00f, "%.2fx")) {
                ApplyDayTimeScale(g_config.dayTimeScale);
            }

            // SECTION 2: KINGDOM, WALLS & TECHNOLOGY
            DrawSectionHeader(TR("SEC_TECH_KINGDOM"));
            if (BeginGrid("KingdomBtns", 3)) {
                GridCell(0, 3); if (ImGui::Button(TR("BTN_UPGRADE_CASTLE"), ImVec2(-FLT_MIN, 32))) InstantCastleUpgrade();
                GridCell(1, 3); if (ImGui::Button(TR("BTN_REPAIR_WALLS"),   ImVec2(-FLT_MIN, 32))) RepairAllWalls();
                GridCell(2, 3); if (ImGui::Button(TR("BTN_COMPLETE_BOAT"),  ImVec2(-FLT_MIN, 32))) CompleteAndLaunchBoat();
                ImGui::EndTable();
            }

            ImGui::Spacing();
            MonitorSnapshot labSnap = GetMonitorSnapshotCopy();
            if (BeginGrid("LabTech", 2)) {
                bool stoneUnlocked = labSnap.stoneUnlocked;
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_UNLOCK_STONE"), &stoneUnlocked)) {
                    SetStoneTechUnlocked(stoneUnlocked);
                    ToastToggle("CHK_UNLOCK_STONE", stoneUnlocked);
                }
                bool ironUnlocked = labSnap.ironUnlocked;
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_UNLOCK_IRON"), &ironUnlocked)) {
                    SetIronTechUnlocked(ironUnlocked);
                    ToastToggle("CHK_UNLOCK_IRON", ironUnlocked);
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_REPAIR_WALLS"), &g_config.indestructibleWalls)) {
                    if (g_config.indestructibleWalls) ApplyIndestructibleWalls();
                    SaveConfig();
                    ToastToggle("CHK_REPAIR_WALLS", g_config.indestructibleWalls);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_AUTO_REPAIR_WALLS"), &g_config.autoRepairWalls)) {
                    SaveConfig();
                    ToastToggle("CHK_AUTO_REPAIR_WALLS", g_config.autoRepairWalls);
                }
                ImGui::EndTable();
            }

            // SECTION 3: CONSTRUCTION, BUILDERS & FOREST
            DrawSectionHeader(TR("SEC_BUILDERS"));
            if (BeginGrid("BuilderChks", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_INSTANT_BUILD"), &g_config.instantBuild)) {
                    SaveConfig();
                    ToastToggle("CHK_INSTANT_BUILD", g_config.instantBuild);
                    QueueAction([]() { UpdateInstantBuild(); });
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_HYPER_BUILDERS"), &g_config.hyperBuilders)) {
                    SaveConfig();
                    ToastToggle("CHK_HYPER_BUILDERS", g_config.hyperBuilders);
                    QueueAction([]() { UpdateBuilderBuffs(); });
                }
                ImGui::EndTable();
            }

            if (g_config.instantBuild) {
                ImGui::BeginDisabled(true);
            }
            if (SliderFloatSaved(TR("SLD_BUILDER_SPEED"), &g_config.builderSpeedMult, 0.5f, 10.0f, "%.1fx", 1.0f)) {
                QueueAction([]() { UpdateBuilderBuffs(); });
            }
            if (SliderFloatSaved(TR("SLD_BUILDER_EFF"), &g_config.builderEfficiency, 0.5f, 10.0f, "%.1fx", 1.0f)) {
                QueueAction([]() { UpdateBuilderBuffs(); });
            }
            if (g_config.instantBuild) {
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                    ImGui::SetTooltip("%s", TR("TIP_BUILD_SPEED_LOCKED"));
                }
            }

            ImGui::Spacing();
            if (BeginGrid("ForestBtns", 2)) {
                GridCell(0, 2); if (ImGui::Button(TR("BTN_CLEAR_FOREST"),       ImVec2(-FLT_MIN, 32))) ClearForestNearWalls();
                GridCell(1, 2); if (ImGui::Button(TR("BTN_CUT_SELECTED_TREES"), ImVec2(-FLT_MIN, 32))) CutSelectedTrees();
                GridCell(0, 2); if (ImGui::Button(TR("BTN_UNMARK_TREES"),       ImVec2(-FLT_MIN, 32))) UnmarkMarkedTrees();
                GridCell(1, 2); if (ImGui::Button(TR("BTN_CANCEL_BUILD"),       ImVec2(-FLT_MIN, 32))) CancelNearestConstruction();
                ImGui::EndTable();
            }
            if (BeginGrid("ForestChks", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_AUTO_CHOP_TREES"), &g_config.autoChopTrees)) {
                    QueueAction([]() { SetAutoChopTrees(g_config.autoChopTrees); });
                    SaveConfig();
                    ToastToggle("CHK_AUTO_CHOP_TREES", g_config.autoChopTrees);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_PROTECT_CAMPS"), &g_config.protectCampsWhenClearing)) {
                    SaveConfig();
                    ToastToggle("CHK_PROTECT_CAMPS", g_config.protectCampsWhenClearing);
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_PROTECT_MERCHANT"), &g_config.protectMerchantCamp)) {
                    SaveConfig();
                    ToastToggle("CHK_PROTECT_MERCHANT", g_config.protectMerchantCamp);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_MARK_ANY_TREE"), &g_config.markAnyTree)) {
                    SaveConfig();
                    ToastToggle("CHK_MARK_ANY_TREE", g_config.markAnyTree);
                }
                ImGui::EndTable();
            }

            // SECTION 4: POPULATION & WILDLIFE
            DrawSectionHeader(TR("SEC_POP_WILDLIFE"));
            if (BeginGrid("PopChks", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_LARGE_CAMPS"), &g_config.largerCamps)) {
                    g_config.campMaxVagrants = g_config.largerCamps ? (g_config.campMaxVagrants < 6 ? 6 : g_config.campMaxVagrants) : 2;
                    SaveConfig();
                    ToastToggle("CHK_LARGE_CAMPS", g_config.largerCamps);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_HOUSING"), &g_config.rapidCitizenHousing)) {
                    SaveConfig();
                    ToastToggle("CHK_HOUSING", g_config.rapidCitizenHousing);
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_ANIMAL_BOOST"), &g_config.animalSpawnBoost)) {
                    SaveConfig();
                    ToastToggle("CHK_ANIMAL_BOOST", g_config.animalSpawnBoost);
                }
                ImGui::EndTable();
            }
            ImGui::Spacing();
            SliderIntSaved(TR("SLD_RECRUIT_CAP"), &g_config.recruitCap, 0, 50, 0);
            SliderIntSaved(TR("SLD_CAMP_MAX_VAGRANTS"), &g_config.campMaxVagrants, 2, 20, 2);
            SliderFloatSaved(TR("SLD_CAMP_SPAWN_RATE"), &g_config.campSpawnRateMult, 0.2f, 10.0f, "%.1fx", 1.0f);
        }

        // ── TAB 4: SPAWNER ───────────────────────────────────────────────
        else if (s_activeTab == TAB_IDX_SPAWNER) {
            DrawTabHeadline(TR("HL_TAB_SPAWNER"), TR("SUB_TAB_SPAWNER"));

            DrawSectionHeader(TR("SEC_SPAWN_PARAMS"));
            SliderIntSaved(TR("SLD_SPAWN_AMOUNT"), &g_config.spawnUnitCount, 1, 50);

            DrawAlignedTextPlain(TR("TXT_SPAWN_LOC"));
            if (BeginGrid("SpawnLoc", 2)) {
                GridCell(0, 2);
                if (RadioButtonSavedBool(TR("OPT_CAMPFIRE"), g_config.spawnAtCampfire)) {
                    g_config.spawnAtCampfire = true;
                    SaveConfig();
                }
                GridCell(1, 2);
                if (RadioButtonSavedBool(TR("OPT_MONARCH"), !g_config.spawnAtCampfire)) {
                    g_config.spawnAtCampfire = false;
                    SaveConfig();
                }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_SPAWN_CIT"));
            float contentW = ImGui::GetWindowContentRegionMax().x - ImGui::GetWindowContentRegionMin().x;
            float uBtnW = (contentW - 32.0f) / 4.0f;
            if (uBtnW < 120.0f) uBtnW = 120.0f;

            DrawUnitButton("UNIT_PEASANT", "Peasant",   ImVec2(uBtnW, 32));
            ResponsiveSameLine(uBtnW);
            DrawUnitButton("UNIT_BEGGAR",  "Beggar",    ImVec2(uBtnW, 32));
            ResponsiveSameLine(uBtnW);
            DrawUnitButton("UNIT_ARCHER",  "Archer",    ImVec2(uBtnW, 32));
            ResponsiveSameLine(uBtnW);
            DrawUnitButton("UNIT_BUILDER", "Worker",    ImVec2(uBtnW, 32));

            DrawUnitButton("UNIT_FARMER",  "Farmer",    ImVec2(uBtnW, 32));
            ResponsiveSameLine(uBtnW);
            DrawUnitButton("UNIT_PIKEMAN", "Pikeman",   ImVec2(uBtnW, 32));
            ResponsiveSameLine(uBtnW);
            DrawUnitButton("UNIT_KNIGHT",  "Knight",    ImVec2(uBtnW, 32));
            ResponsiveSameLine(uBtnW);
            DrawUnitButton("UNIT_NORSE",   "Berserker", ImVec2(uBtnW, 32));

            DrawUnitButton("UNIT_SHOGUN",  "Ninja",          ImVec2(uBtnW, 32));
            ResponsiveSameLine(uBtnW);
            DrawUnitButton("UNIT_JAVELIN", "JavelinThrower", ImVec2(uBtnW, 32));

            DrawSectionHeader(TR("SEC_SPAWN_HERM"));
            float hBtnW = (contentW - 32.0f) / 4.0f;
            if (hBtnW < 130.0f) hBtnW = 130.0f;

            DrawHermitButton("HERMIT_BAKER",      "Baker",      ImVec2(hBtnW, 32));
            ResponsiveSameLine(hBtnW);
            DrawHermitButton("HERMIT_BALLISTA",   "Ballista",   ImVec2(hBtnW, 32));
            ResponsiveSameLine(hBtnW);
            DrawHermitButton("HERMIT_STABLE",     "Stable",     ImVec2(hBtnW, 32));
            ResponsiveSameLine(hBtnW);
            DrawHermitButton("HERMIT_HORN",       "Horn",       ImVec2(hBtnW, 32));

            DrawHermitButton("HERMIT_FIRE",       "Fire",       ImVec2(hBtnW, 32));
            ResponsiveSameLine(hBtnW);
            DrawHermitButton("HERMIT_WARRIOR",    "Warrior",    ImVec2(hBtnW, 32));
            ResponsiveSameLine(hBtnW);
            DrawHermitButton("HERMIT_PERSEPHONE", "Persephone", ImVec2(hBtnW, 32));
            ResponsiveSameLine(hBtnW);
            DrawHermitButton("HERMIT_DEMOLISHER", "Demolisher", ImVec2(hBtnW, 32));

            DrawSectionHeader(TR("SEC_SPAWN_ANIMALS"));
            float aBtnW = (contentW - 32.0f) / 4.0f;
            if (aBtnW < 125.0f) aBtnW = 125.0f;

            if (ImGui::Button(TR("ANIMAL_DEER"),   ImVec2(aBtnW, 32))) SpawnAnimal("Deer", g_config.spawnUnitCount);
            ResponsiveSameLine(aBtnW);
            if (ImGui::Button(TR("ANIMAL_RABBIT"), ImVec2(aBtnW, 32))) SpawnAnimal("Rabbit", g_config.spawnUnitCount);
            ResponsiveSameLine(aBtnW);
            if (ImGui::Button(TR("ANIMAL_BOAR"),   ImVec2(aBtnW, 32))) SpawnAnimal("Boar", g_config.spawnUnitCount);
            ResponsiveSameLine(aBtnW);
            if (ImGui::Button(TR("ANIMAL_PIGLET"), ImVec2(aBtnW, 32))) SpawnAnimal("Piglet", g_config.spawnUnitCount);

            DrawSectionHeader(TR("SEC_SPAWN_MOUNTS"));
            float mBtnW = (contentW - 32.0f) / 4.0f;
            if (mBtnW < 125.0f) mBtnW = 125.0f;

            DrawMountButton("MOUNT_DEFAULT_HORSE", "Default Horse",     ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_FAST_HORSE",    "Swift Horse",       ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_STAMINA_HORSE", "Stamina Horse",     ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_BURST_HORSE",   "Burst Horse",       ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_WARHORSE",      "Warhorse",          ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_GRIFFIN",       "Griffin",           ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_STAG",          "Great Stag",        ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_BEAR",          "Great Bear",        ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_LIZARD",        "Lizard",            ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_UNICORN",       "Unicorn",           ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_UNDEAD",        "Undead Steed",      ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_WOLF",          "Dire Wolf",         ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_SLEIPNIR",      "Sleipnir",          ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_KELPIE",        "Kelpie",            ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_BOAR",          "Golden Boar",       ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_DAYNIGHT",      "Day & Night Horse", ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_CATCART",       "Cat Cart",          ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_BEETLE",        "Stag Beetle",       ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_PEGASUS",       "Pegasus",           ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_CERBERUS",      "Cerberus",          ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_CHIMERA",       "Chimera",           ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_DONKEY",        "Donkey",            ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_HIPPOCAMPUS",   "Hippocampus",       ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_HOUND",         "Molossian Hound",   ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_SPIDER",        "Spider",            ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_GAMIGIN",       "Gamigin",           ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_RAINBOW",       "Rainbow Pony",      ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_GOLEM",         "Golem",             ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_REINDEER",      "Reindeer",          ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_CHARIOT",       "Sun Chariot",       ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_CAMEL",         "Camel",             ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_CROCODILE",     "Crocodile",         ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_BLACK_CAT",     "Black Cat",         ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_SCARAB",        "Scarab",            ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_SCORPION",      "Scorpion",          ImVec2(mBtnW, 32));
            ResponsiveSameLine(mBtnW);
            DrawMountButton("MOUNT_EGYPT_CHARIOT", "Egypt Chariot",     ImVec2(mBtnW, 32));

            DrawMountButton("MOUNT_SKELETON_HORSE","Skeleton Horse",    ImVec2(mBtnW, 32));

            DrawSectionHeader(TR("SEC_SPAWN_GREED"));
            float gBtnW = (contentW - 32.0f) / 4.0f;
            if (gBtnW < 125.0f) gBtnW = 125.0f;

            if (ImGui::Button(TR("GREED_GREEDLING"), ImVec2(gBtnW, 32))) SpawnEnemyType(0, g_config.spawnUnitCount);
            ResponsiveSameLine(gBtnW);
            if (ImGui::Button(TR("GREED_FLYER"),     ImVec2(gBtnW, 32))) SpawnEnemyType(4, g_config.spawnUnitCount);
            ResponsiveSameLine(gBtnW);
            if (ImGui::Button(TR("GREED_STEALER"),   ImVec2(gBtnW, 32))) SpawnEnemyType(7, g_config.spawnUnitCount);
            ResponsiveSameLine(gBtnW);
            if (ImGui::Button(TR("GREED_BREEDER"),   ImVec2(gBtnW, 32))) SpawnEnemyType(5, g_config.spawnUnitCount);

            if (ImGui::Button(TR("GREED_CRUSHER"),   ImVec2(gBtnW, 32))) SpawnEnemyType(10, g_config.spawnUnitCount);
            ResponsiveSameLine(gBtnW);
            if (ImGui::Button(TR("GREED_KNIGHT"),    ImVec2(gBtnW, 32))) SpawnEnemyType(11, g_config.spawnUnitCount);
            ResponsiveSameLine(gBtnW);
            if (ImGui::Button(TR("GREED_ARCHER"),    ImVec2(gBtnW, 32))) SpawnEnemyType(12, g_config.spawnUnitCount);
            ResponsiveSameLine(gBtnW);
            bool lurkerValid = (GetActiveBiomeIndex() == 6);
            if (!lurkerValid) ImGui::BeginDisabled(true);
            {
                bool lurkerAvail = (GetActiveBiomeIndex() == 5);
                if (!lurkerAvail) ImGui::BeginDisabled(true);
                if (ImGui::Button(TR("GREED_LURKER"), ImVec2(gBtnW, 32))) SpawnEnemyType(14, g_config.spawnUnitCount);
                if (!lurkerAvail) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                        ImGui::SetTooltip("%s", TR("TIP_NOT_AVAIL"));
                    }
                }
            }
            if (!lurkerValid) {
                ImGui::EndDisabled();
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
                    ImGui::SetTooltip("%s (Pharaoh Lands)", TR("TIP_NOT_AVAIL"));
                }
            }
        }

        // ── TAB 5: HARD MODE ─────────────────────────────────────────────
        else if (s_activeTab == TAB_IDX_HARD) {
            DrawTabHeadline(TR("HL_TAB_HARD"), TR("SUB_TAB_HARD"));

            DrawSectionHeader(TR("SEC_DIFFICULTY"));
            SliderFloatSaved(TR("SLD_ENEMY_WAVE"), &g_config.waveMultiplier, 0.1f, 10.0f, "%.1fx");
            SliderFloatSaved(TR("SLD_ENEMY_SPEED_H"), &g_config.enemySpeedMultiplier, 0.5f, 3.0f, "%.1fx");
            SliderFloatSaved(TR("SLD_PORTAL_SPAWN_H"), &g_config.portalSpawnRate, 0.1f, 5.0f, "%.1fx");
            SliderFloatSaved(TR("SLD_QUEEN_HP"), &g_config.greedQueenHPScale, 0.5f, 5.0f, "%.1fx");
            SliderFloatSaved(TR("SLD_DIRECTOR_H"), &g_config.directorThreatMult, 0.1f, 30.0f, "%.1fx");

            DrawSectionHeader(TR("SEC_RULES"));
            if (CheckboxSaved(TR("CHK_NO_CROWN_STEAL"), &g_config.noCrownStealing)) {
                SaveConfig();
                ToastToggle("CHK_NO_CROWN_STEAL", g_config.noCrownStealing);
            }
            DrawAlignedText(ImVec4(0.65f, 0.55f, 0.35f, 1.0f), TR("TXT_NOTE_CROWN"));
        }

        // ── TAB 6: MONITOR ────────────────────────────────────────────────
        else if (s_activeTab == TAB_IDX_MONITOR) {
            DrawTabHeadline(TR("HL_TAB_MONITOR"), TR("SUB_TAB_MONITOR"));
            RenderMonitorControlCenterTab();
        }

#if KE_ENABLE_MUSIC_HUB
        // ── MUSIC JUKEBOX (Dev build) ────────────────────────────────────
        else if (s_activeTab == TAB_IDX_MUSIC) {
            DrawTabHeadline(TR("HL_TAB_MUSIC"), TR("SUB_TAB_MUSIC"));
            MusicSnapshot mSnap = GetMusicSnapshot();

            auto FormatTimeMMSS = [](float sec, char* out, size_t cap) {
                if (sec < 0.0f) sec = 0.0f;
                int total = (int)(sec + 0.5f);
                int m = total / 60;
                int s = total % 60;
                snprintf(out, cap, "%02d:%02d", m, s);
            };

            DrawSectionHeader(TR("SEC_MUSIC_NOW"));
            float nowCardH = ImGui::GetTextLineHeightWithSpacing() * 4.6f + 42.0f * scale;
            ImGui::BeginChild("NowPlayingCard", ImVec2(0, nowCardH), true);
            {
                if (mSnap.isPlaying || mSnap.isPaused) {
                    const char* statusTxt = mSnap.isPlaying ? TR("LBL_MUSIC_PLAYING") : TR("LBL_MUSIC_PAUSED");
                    ImVec4 statusCol = mSnap.isPlaying ? ImVec4(0.35f, 0.90f, 0.45f, 1.0f) : ImVec4(0.95f, 0.80f, 0.25f, 1.0f);
                    ImGui::TextColored(statusCol, "[%s]", statusTxt);
                    ImGui::SameLine();
                }
                if (!mSnap.currentTrackName.empty()) {
                    ImGui::TextColored(ImVec4(0.98f, 0.86f, 0.45f, 1.0f), "%s", mSnap.currentTrackName.c_str());
                } else {
                    ImGui::TextColored(ImVec4(0.68f, 0.64f, 0.56f, 1.0f), "%s", TR("LBL_MUSIC_IDLE"));
                }

                if (mSnap.currentIndex >= 0 && mSnap.currentIndex < (int)mSnap.tracks.size()) {
                    const MusicTrackInfo& curTr = mSnap.tracks[mSnap.currentIndex];
                    ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 36.0f * scale);
                    ImGui::PushStyleColor(ImGuiCol_Text, curTr.isFavorite ? ImVec4(0.98f, 0.82f, 0.22f, 1.0f) : ImVec4(0.55f, 0.52f, 0.46f, 1.0f));
                    if (ImGui::SmallButton(curTr.isFavorite ? "[*]##NowFav" : "[ ]##NowFav")) {
                        MusicToggleFavorite(curTr.rawName);
                    }
                    ImGui::PopStyleColor();
                }

                ImGui::Spacing();

                // Interactive Seek / Timeline Scrubber
                static bool s_scrubbing = false;
                static float s_scrubVal = 0.0f;
                float dispCur = s_scrubbing ? s_scrubVal : mSnap.currentTime;
                float maxLen = (mSnap.totalLength > 0.1f) ? mSnap.totalLength : 1.0f;
                char curBuf[16], totBuf[16], ovBuf[48];
                FormatTimeMMSS(dispCur, curBuf, sizeof(curBuf));
                FormatTimeMMSS(mSnap.totalLength, totBuf, sizeof(totBuf));
                snprintf(ovBuf, sizeof(ovBuf), "%s / %s", curBuf, totBuf);

                bool noTrackLen = (mSnap.totalLength <= 0.1f);
                if (noTrackLen) ImGui::BeginDisabled(true);
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::SliderFloat("##MusicSeekBar", &dispCur, 0.0f, maxLen, "", ImGuiSliderFlags_NoRoundToFormat)) {
                    s_scrubbing = true;
                    s_scrubVal = dispCur;
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    MusicSeek(s_scrubVal);
                    s_scrubbing = false;
                } else if (!ImGui::IsItemActive()) {
                    s_scrubbing = false;
                }
                {
                    ImVec2 rMin = ImGui::GetItemRectMin();
                    ImVec2 rMax = ImGui::GetItemRectMax();
                    ImVec2 txtSz = ImGui::CalcTextSize(ovBuf);
                    ImVec2 txtPos(rMin.x + (rMax.x - rMin.x - txtSz.x) * 0.5f, rMin.y + (rMax.y - rMin.y - txtSz.y) * 0.5f);
                    ImGui::GetWindowDrawList()->AddText(txtPos, IM_COL32(235, 228, 210, noTrackLen ? 120 : 255), ovBuf);
                }
                if (noTrackLen) ImGui::EndDisabled();

                ImGui::Spacing();
                if (BeginGrid("MusicTransportBar", 4)) {
                    GridCell(0, 4);
                    if (ImGui::Button(TR("BTN_MUSIC_PREV"), ImVec2(-FLT_MIN, 30.0f))) {
                        MusicPrev();
                    }
                    GridCell(1, 4);
                    const char* ppLabel = mSnap.isPlaying ? TR("BTN_MUSIC_PAUSE") : TR("BTN_MUSIC_PLAY");
                    if (ImGui::Button(ppLabel, ImVec2(-FLT_MIN, 30.0f))) {
                        MusicTogglePause();
                    }
                    GridCell(2, 4);
                    if (ImGui::Button(TR("BTN_MUSIC_STOP"), ImVec2(-FLT_MIN, 30.0f))) {
                        MusicStop();
                    }
                    GridCell(3, 4);
                    if (ImGui::Button(TR("BTN_MUSIC_NEXT"), ImVec2(-FLT_MIN, 30.0f))) {
                        MusicNext();
                    }
                    ImGui::EndTable();
                }
            }
            ImGui::EndChild();

            DrawSectionHeader(TR("SEC_MUSIC_CONTROLS"));
            DrawAlignedText(ImVec4(0.85f, 0.80f, 0.70f, 1.0f), TR("LBL_MUSIC_REPEAT"));
            const char* repKeys[4] = { "OPT_REPEAT_OFF", "OPT_REPEAT_ONE", "OPT_REPEAT_ALL", "OPT_REPEAT_SHUFFLE" };
            if (BeginGrid("MusicRepeatPills", 4)) {
                for (int rm = 0; rm < 4; rm++) {
                    GridCell(rm, 4);
                    bool active = (g_config.musicRepeatMode == rm);
                    if (active) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.32f, 0.24f, 0.12f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.96f, 0.80f, 0.24f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.90f, 0.40f, 1.0f));
                    }
                    if (ImGui::Button(TR(repKeys[rm]), ImVec2(-FLT_MIN, 28.0f))) {
                        MusicSetRepeatMode(rm);
                        SaveConfig();
                    }
                    if (active) ImGui::PopStyleColor(3);
                }
                ImGui::EndTable();
            }

            ImGui::Spacing();
            {
                DrawAlignedText(ImVec4(0.88f, 0.84f, 0.76f, 1.0f), TR("SLD_MUSIC_SPEED"));
                ImGui::SetNextItemWidth(-FLT_MIN);
                if (ImGui::SliderFloat("##MusicPitchSlider", &g_config.musicPitch, 0.50f, 2.00f, "%.2fx")) {
                    MusicSetPitch(g_config.musicPitch);
                    MarkConfigDirty();
                }
                const float presets[4] = { 0.75f, 1.00f, 1.25f, 1.50f };
                const char* presetLbls[4] = { "0.75x", "1.0x", "1.25x", "1.5x" };
                if (BeginGrid("MusicSpeedPresets", 4)) {
                    for (int pi = 0; pi < 4; pi++) {
                        GridCell(pi, 4);
                        bool curP = (fabsf(g_config.musicPitch - presets[pi]) < 0.02f);
                        if (curP) {
                            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.30f, 0.22f, 0.10f, 1.0f));
                            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.95f, 0.78f, 0.25f, 1.0f));
                        }
                        if (ImGui::Button(presetLbls[pi], ImVec2(-FLT_MIN, 24.0f))) {
                            MusicSetPitch(presets[pi]);
                            SaveConfig();
                        }
                        if (curP) ImGui::PopStyleColor(2);
                    }
                    ImGui::EndTable();
                }
            }

            SliderFloatSaved(TR("SLD_MUSIC_FADE"), &g_config.musicFadeDuration, 0.0f, 3.0f, "%.1fs", 0.8f);

            ImGui::Spacing();
            if (BeginGrid("MusicRadioToggles", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_MUSIC_LOCK"), &g_config.musicBlockDirector)) {
                    MusicSetBlockDirector(g_config.musicBlockDirector);
                    SaveConfig();
                    ToastToggle("CHK_MUSIC_LOCK", g_config.musicBlockDirector);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_MUSIC_ONLY"), &g_config.musicOnlyMuteSfx)) {
                    MusicSetOnlyMode(g_config.musicOnlyMuteSfx);
                    SaveConfig();
                    ToastToggle("CHK_MUSIC_ONLY", g_config.musicOnlyMuteSfx);
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_MUSIC_FAV_ONLY"), &g_config.musicFavoritesOnly)) {
                    SaveConfig();
                    ToastToggle("CHK_MUSIC_FAV_ONLY", g_config.musicFavoritesOnly);
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_MUSIC_TOASTS"), &g_config.musicShowToasts)) {
                    SaveConfig();
                    ToastToggle("CHK_MUSIC_TOASTS", g_config.musicShowToasts);
                }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_MUSIC_MIXER"));
            {
                static float s_uiMusicVol = 0.5f;
                static float s_uiSfxVol   = 1.0f;
                static bool s_volSyncedOnce = false;
                static DWORD s_volHoldUntil = 0;
                if (!s_volSyncedOnce && mSnap.ready) {
                    s_uiMusicVol = mSnap.musicVolume;
                    s_uiSfxVol = mSnap.sfxVolume;
                    s_volSyncedOnce = true;
                }
                DWORD nowVolMs = GetTickCount();
                if (BeginGrid("MusicMixerGrid", 2)) {
                    GridCell(0, 2);
                    DrawAlignedText(ImVec4(0.88f, 0.84f, 0.76f, 1.0f), TR("SLD_MUSIC_VOL"));
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    int mPct = (int)(s_uiMusicVol * 100.0f + 0.5f);
                    if (ImGui::SliderInt("##MusicVolSlider", &mPct, 0, 100, "%d%%")) {
                        s_uiMusicVol = mPct / 100.0f;
                        MusicSetVolumes(s_uiMusicVol, s_uiSfxVol);
                        s_volHoldUntil = nowVolMs + 350;
                    } else if (!ImGui::IsItemActive() && nowVolMs > s_volHoldUntil && mSnap.ready) {
                        s_uiMusicVol = mSnap.musicVolume;
                    }

                    GridCell(1, 2);
                    DrawAlignedText(ImVec4(0.88f, 0.84f, 0.76f, 1.0f), TR("SLD_SFX_VOL"));
                    ImGui::SetNextItemWidth(-FLT_MIN);
                    int sPct = (int)(s_uiSfxVol * 100.0f + 0.5f);
                    if (ImGui::SliderInt("##SfxVolSlider", &sPct, 0, 100, "%d%%")) {
                        s_uiSfxVol = sPct / 100.0f;
                        MusicSetVolumes(s_uiMusicVol, s_uiSfxVol);
                        s_volHoldUntil = nowVolMs + 350;
                    } else if (!ImGui::IsItemActive() && nowVolMs > s_volHoldUntil && mSnap.ready) {
                        s_uiSfxVol = mSnap.sfxVolume;
                    }
                    ImGui::EndTable();
                }
            }

            DrawSectionHeader(TR("SEC_MUSIC_LIBRARY"));
            static char s_musicSearch[64] = "";
            static bool s_musicFavFilter = false;

            if (BeginGrid("MusicSearchBar", 4)) {
                GridCell(0, 4);
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::InputTextWithHint("##MusicSearch", TR("LBL_MUSIC_SEARCH"), s_musicSearch, sizeof(s_musicSearch));

                GridCell(1, 4);
                if (!s_musicFavFilter) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.28f, 0.21f, 0.11f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.94f, 0.76f, 0.20f, 1.0f));
                }
                if (ImGui::Button(TR("BTN_MUSIC_ALL"), ImVec2(-FLT_MIN, 26.0f))) s_musicFavFilter = false;
                if (!s_musicFavFilter) ImGui::PopStyleColor(2);

                GridCell(2, 4);
                if (s_musicFavFilter) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.28f, 0.21f, 0.11f, 1.0f));
                    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.94f, 0.76f, 0.20f, 1.0f));
                }
                if (ImGui::Button(TR("BTN_MUSIC_FAVS"), ImVec2(-FLT_MIN, 26.0f))) s_musicFavFilter = true;
                if (s_musicFavFilter) ImGui::PopStyleColor(2);

                GridCell(3, 4);
                if (ImGui::Button(TR("BTN_MUSIC_REFRESH"), ImVec2(-FLT_MIN, 26.0f))) {
                    MusicRefreshLibrary();
                }
                ImGui::EndTable();
            }

            std::string searchLower = s_musicSearch;
            std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), ::tolower);

            std::vector<const MusicTrackInfo*> filtered;
            filtered.reserve(mSnap.tracks.size());
            for (const auto& tr : mSnap.tracks) {
                if (s_musicFavFilter && !tr.isFavorite) continue;
                if (!searchLower.empty()) {
                    std::string dn = tr.displayName;
                    std::transform(dn.begin(), dn.end(), dn.begin(), ::tolower);
                    std::string rn = tr.rawName;
                    std::transform(rn.begin(), rn.end(), rn.begin(), ::tolower);
                    if (dn.find(searchLower) == std::string::npos && rn.find(searchLower) == std::string::npos) continue;
                }
                filtered.push_back(&tr);
            }

            DrawAlignedText(ImVec4(0.68f, 0.64f, 0.56f, 1.0f), TR_FMT("LBL_MUSIC_COUNT_FMT", (int)filtered.size(), (int)mSnap.tracks.size()).c_str());

            float listH = ImGui::GetContentRegionAvail().y - 6.0f;
            if (listH < 180.0f * scale) listH = 180.0f * scale;
            ImGui::BeginChild("MusicTrackList", ImVec2(0, listH), true);
            {
                for (const MusicTrackInfo* tr : filtered) {
                    ImGui::PushID(tr->index);
                    bool isCur = (tr->index == mSnap.currentIndex);
                    char durBuf[16] = "--:--";
                    if (tr->durationSec > 0.1f) FormatTimeMMSS(tr->durationSec, durBuf, sizeof(durBuf));

                    std::string rowLbl;
                    if (isCur) rowLbl = mSnap.isPaused ? "[||] " : "[> ] ";
                    else       rowLbl = "     ";
                    rowLbl += tr->displayName;
                    if (tr->category == "Special") rowLbl += "  [Special]";

                    float availW = ImGui::GetContentRegionAvail().x;
                    float durW = ImGui::CalcTextSize("00:00").x;
                    float favBtnW = std::max(36.0f * scale, ImGui::CalcTextSize("[*]").x + 14.0f * scale);
                    float btnW = std::max(80.0f * scale, availW - durW - favBtnW - 22.0f * scale);

                    if (isCur) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.28f, 0.21f, 0.11f, 0.95f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.98f, 0.86f, 0.35f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.94f, 0.75f, 0.20f, 0.85f));
                    } else {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.11f, 0.08f, 0.80f));
                        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.86f, 0.82f, 0.74f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.30f, 0.24f, 0.16f, 0.35f));
                    }
                    if (ImGui::Button(rowLbl.c_str(), ImVec2(btnW, 26.0f))) {
                        MusicPlayIndex(tr->index);
                    }
                    ImGui::PopStyleColor(3);

                    ImGui::SameLine();
                    ImGui::TextColored(ImVec4(0.65f, 0.62f, 0.55f, 1.0f), "%s", durBuf);
                    ImGui::SameLine();
                    ImGui::PushStyleColor(ImGuiCol_Text, tr->isFavorite ? ImVec4(0.98f, 0.82f, 0.22f, 1.0f) : ImVec4(0.55f, 0.52f, 0.46f, 1.0f));
                    if (ImGui::Button(tr->isFavorite ? "[*]" : "[ ]", ImVec2(favBtnW, 26.0f))) {
                        MusicToggleFavorite(tr->rawName);
                    }
                    ImGui::PopStyleColor();
                    ImGui::PopID();
                }
            }
            ImGui::EndChild();
        }
#endif

        // ── SETTINGS ─────────────────────────────────────────────────────
        else if (s_activeTab == TAB_IDX_SETTINGS) {
            DrawTabHeadline(TR("HL_TAB_SETTINGS"), TR("SUB_TAB_SETTINGS"));

            DrawSectionHeader(TR("SEC_LANGUAGE"));
            int langIdx = (int)g_config.language;
            static const std::string s_arabicLabel = ShapeDynamic("العربية (Arabic)");

            auto EmitLangToast = [](const char* langNameRaw) {
                std::string msg = TR_FMT("TOAST_LANG_SET", langNameRaw);
                AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Info, "%s", msg.c_str());
            };

            if (BeginGrid("LangGrid", 3)) {
                GridCell(0, 3);
                if (RadioButtonSavedInt("English", &langIdx, 0)) {
                    g_config.language = Lang::English;
                    SetLanguage(Lang::English);
                    LogAction("Language", LogType::Info, "Language switched to English");
                    EmitLangToast("English");
                    SaveConfig();
                }
                GridCell(1, 3);
                if (RadioButtonSavedInt("简体中文", &langIdx, 1)) {
                    g_config.language = Lang::Chinese;
                    SetLanguage(Lang::Chinese);
                    LogAction("Language", LogType::Info, "Language switched to Simplified Chinese (简体中文)");
                    EmitLangToast("简体中文");
                    SaveConfig();
                }
                GridCell(2, 3);
                if (RadioButtonSavedInt("한국어", &langIdx, 2)) {
                    g_config.language = Lang::Korean;
                    SetLanguage(Lang::Korean);
                    LogAction("Language", LogType::Info, "Language switched to Korean (한국어)");
                    EmitLangToast("한국어");
                    SaveConfig();
                }

                GridCell(0, 3);
                if (RadioButtonSavedInt("Español", &langIdx, 3)) {
                    g_config.language = Lang::Spanish;
                    SetLanguage(Lang::Spanish);
                    LogAction("Language", LogType::Info, "Language switched to Spanish (Español)");
                    EmitLangToast("Español");
                    SaveConfig();
                }
                GridCell(1, 3);
                if (RadioButtonSavedInt("Deutsch", &langIdx, 4)) {
                    g_config.language = Lang::German;
                    SetLanguage(Lang::German);
                    LogAction("Language", LogType::Info, "Language switched to German (Deutsch)");
                    EmitLangToast("Deutsch");
                    SaveConfig();
                }
                GridCell(2, 3);
                if (RadioButtonSavedInt("Français", &langIdx, 5)) {
                    g_config.language = Lang::French;
                    SetLanguage(Lang::French);
                    LogAction("Language", LogType::Info, "Language switched to French (Français)");
                    EmitLangToast("Français");
                    SaveConfig();
                }

                GridCell(0, 3);
                if (RadioButtonSavedInt(s_arabicLabel.c_str(), &langIdx, 6)) {
                    g_config.language = Lang::Arabic;
                    SetLanguage(Lang::Arabic);
                    LogAction("Language", LogType::Info, "Language switched to Arabic (العربية)");
                    EmitLangToast("العربية (Arabic)");
                    SaveConfig();
                }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_MODULES"));
            if (BeginGrid("SettingsMod", 2)) {
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_MINIMAP"), &g_config.enableMinimap)) {
                    LogAction("Modules", LogType::Action, "Minimap %s", g_config.enableMinimap ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_MINIMAP", g_config.enableMinimap);
                    SaveConfig();
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_STAMINA_BAR"), &g_config.enableStaminaBar)) {
                    LogAction("Modules", LogType::Action, "Stamina Bar %s", g_config.enableStaminaBar ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_STAMINA_BAR", g_config.enableStaminaBar);
                    SaveConfig();
                }

                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_HOTKEYS"), &g_config.enableHotkeys)) {
                    LogAction("Modules", LogType::Action, "Hotkeys %s", g_config.enableHotkeys ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_HOTKEYS", g_config.enableHotkeys);
                    SaveConfig();
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_BOLD_FONT"), &g_config.boldFont)) {
                    LogAction("Display", LogType::Info, "Bolder text font %s", g_config.boldFont ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_BOLD_FONT", g_config.boldFont);
                    SaveConfig();
                }

                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_NOTIFICATIONS"), &g_config.showNotifications)) {
                    LogAction("Modules", LogType::Action, "On-screen notifications %s", g_config.showNotifications ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_NOTIFICATIONS", g_config.showNotifications);
                    SaveConfig();
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_PERSIST_SETTINGS"), &g_config.persistAcrossCampaigns)) {
                    LogAction("Settings", LogType::Action, "Save mod options across campaigns %s", g_config.persistAcrossCampaigns ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_PERSIST_SETTINGS", g_config.persistAcrossCampaigns);
                    SaveConfig();
                }
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_12H_CLOCK"), &g_config.use12HourClock)) {
                    LogAction("Modules", LogType::Action, "12-Hour Clock (AM/PM) %s", g_config.use12HourClock ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_12H_CLOCK", g_config.use12HourClock);
                    SaveConfig();
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_PERF_MODE"), &g_config.performanceMode)) {
                    LogAction("Modules", LogType::Action, "Performance Mode (Trim Off-Screen FX) %s", g_config.performanceMode ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_PERF_MODE", g_config.performanceMode);
                    SaveConfig();
                }

                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_TOP_BAR_HUD"), &g_config.showTopBarHud)) {
                    LogAction("Modules", LogType::Action, "Top-Center HUD %s", g_config.showTopBarHud ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_TOP_BAR_HUD", g_config.showTopBarHud);
                    SaveConfig();
                }
                GridCell(1, 2);
                if (CheckboxSaved(TR("CHK_ALWAYS_SHOW_CURSOR"), &g_config.alwaysShowCursor)) {
                    LogAction("Modules", LogType::Action, "Always Show Cursor %s", g_config.alwaysShowCursor ? "ENABLED" : "DISABLED");
                    ToastToggle("CHK_ALWAYS_SHOW_CURSOR", g_config.alwaysShowCursor);
                    SaveConfig();
                }

                extern bool g_mapFull;
                GridCell(0, 2);
                if (CheckboxSaved(TR("CHK_MAP_REVEAL"), &g_mapFull)) {
                    ToastToggle("CHK_MAP_REVEAL", g_mapFull);
                }
                ImGui::EndTable();
            }

            ImGui::Spacing();
            std::string stamStyleStr = TR_FMT("LBL_STAM_STYLE", GetStaminaStyleRawName());
            std::string stamPosStr = TR_FMT("LBL_STAM_POS", GetStaminaPositionRawName());
            if (BeginGrid("SettingsStam", 2)) {
                GridCell(0, 2);
                if (ImGui::Button(stamStyleStr.c_str(), ImVec2(-FLT_MIN, 30))) {
                    CycleStaminaBarStyle();
                }
                GridCell(1, 2);
                if (ImGui::Button(stamPosStr.c_str(), ImVec2(-FLT_MIN, 30))) {
                    CycleStaminaBarPosition();
                }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_HOTKEYS"));
            const char* menuKeyNames[] = { "F1", "F2", "F3", "F5", "F7", "F8", "F9", "F10", "F11", "Insert", "Home" };
            const int menuKeyCodes[]   = { VK_F1, VK_F2, VK_F3, VK_F5, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, VK_INSERT, VK_HOME };
            int curMenuKeyIdx = 0;
            for (int k = 0; k < 11; k++) {
                if (menuKeyCodes[k] == g_config.menuKey) { curMenuKeyIdx = k; break; }
            }
            if (DrawLabeledCombo("##MenuKeyCombo", "LBL_MENU_KEY", &curMenuKeyIdx, menuKeyNames, 11, 130.0f * scale)) {
                g_config.menuKey = menuKeyCodes[curMenuKeyIdx];
                SaveConfig();
            }

            ImGui::Spacing();
            const char* topBarKeyNames[] = { TR("KEY_F4_SYNC"), "F5", "F6", "F7", "F8", "F9", "F10", "F11", TR("KEY_NONE_OPT") };
            const int topBarKeyCodes[]   = { VK_F4, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9, VK_F10, VK_F11, 0 };
            int curTopBarKeyIdx = 1;
            for (int k = 0; k < 9; k++) {
                if (topBarKeyCodes[k] == g_config.topBarKey) { curTopBarKeyIdx = k; break; }
            }
            if (DrawLabeledCombo("##TopBarKeyCombo", "LBL_TOP_BAR_KEY", &curTopBarKeyIdx, topBarKeyNames, 9, 175.0f * scale)) {
                g_config.topBarKey = topBarKeyCodes[curTopBarKeyIdx];
                SaveConfig();
            }

            ImGui::Spacing();
            const char* dropCoinKeyNames[] = { "C", "V", "B", "X", "1" };
            const int dropCoinKeyCodes[]   = { 'C', 'V', 'B', 'X', '1' };
            int curCoinKeyIdx = 0;
            for (int k = 0; k < 5; k++) {
                if (dropCoinKeyCodes[k] == g_config.dropCoinsKey) { curCoinKeyIdx = k; break; }
            }
            if (DrawLabeledCombo("##DropCoinKeyCombo", "LBL_DROP_COIN_KEY", &curCoinKeyIdx, dropCoinKeyNames, 5, 100.0f * scale)) {
                g_config.dropCoinsKey = dropCoinKeyCodes[curCoinKeyIdx];
                SaveConfig();
            }
            SliderIntSaved(TR("SLD_DROP_COIN_AMT"), &g_config.dropCoinCount, 1, 50, 10);

            ImGui::Spacing();
            const char* dropGemKeyNames[] = { "G", "H", "J", "Z", "2" };
            const int dropGemKeyCodes[]   = { 'G', 'H', 'J', 'Z', '2' };
            int curGemKeyIdx = 0;
            for (int k = 0; k < 5; k++) {
                if (dropGemKeyCodes[k] == g_config.dropGemsKey) { curGemKeyIdx = k; break; }
            }
            if (DrawLabeledCombo("##DropGemKeyCombo", "LBL_DROP_GEM_KEY", &curGemKeyIdx, dropGemKeyNames, 5, 100.0f * scale)) {
                g_config.dropGemsKey = dropGemKeyCodes[curGemKeyIdx];
                SaveConfig();
            }
            SliderIntSaved(TR("SLD_DROP_GEM_AMT"), &g_config.dropGemCount, 1, 10, 2);

            ImGui::Spacing();
            const char* cutTreeKeyNames[] = { "T", "K", "L", "Y", "U", TR("KEY_NONE_OPT") };
            const int cutTreeKeyCodes[]   = { 'T', 'K', 'L', 'Y', 'U', 0 };
            int curCutTreeIdx = 0;
            for (int k = 0; k < 6; k++) {
                if (cutTreeKeyCodes[k] == g_config.cutTreesKey) { curCutTreeIdx = k; break; }
            }
            if (DrawLabeledCombo("##CutTreesKeyCombo", "LBL_CUT_TREES_KEY", &curCutTreeIdx, cutTreeKeyNames, 6, 130.0f * scale)) {
                g_config.cutTreesKey = cutTreeKeyCodes[curCutTreeIdx];
                SaveConfig();
            }

            ImGui::Spacing();
            const char* autoChopKeyNames[] = { TR("KEY_NONE_OPT"), "Y", "K", "L", "U", "F6", "F7" };
            const int autoChopKeyCodes[]   = { 0, 'Y', 'K', 'L', 'U', VK_F6, VK_F7 };
            int curAutoChopIdx = 0;
            for (int k = 0; k < 7; k++) {
                if (autoChopKeyCodes[k] == g_config.autoChopKey) { curAutoChopIdx = k; break; }
            }
            if (DrawLabeledCombo("##AutoChopKeyCombo", "LBL_AUTO_CHOP_KEY", &curAutoChopIdx, autoChopKeyNames, 7, 130.0f * scale)) {
                g_config.autoChopKey = autoChopKeyCodes[curAutoChopIdx];
                SaveConfig();
            }

            ImGui::Spacing();
            const char* remoteBuyKeyNames[] = { "1", "2", "3", "4", "5", "6", "7", "B", "R", "T", "F6", "F7", "F8", TR("KEY_NONE_OPT") };
            const int   remoteBuyKeyCodes[] = { '1', '2', '3', '4', '5', '6', '7', 'B', 'R', 'T', VK_F6, VK_F7, VK_F8, 0 };
            auto DrawRemoteBuyKey = [&](const char* comboId, const char* labelKey, int& cfgKey) {
                int idx = 13;
                for (int k = 0; k < 14; ++k) {
                    if (remoteBuyKeyCodes[k] == cfgKey) { idx = k; break; }
                }
                if (DrawLabeledCombo(comboId, labelKey, &idx, remoteBuyKeyNames, 14, 130.0f * scale)) {
                    cfgKey = remoteBuyKeyCodes[idx];
                    SaveConfig();
                }
            };
            DrawRemoteBuyKey("##BuyArcherKeyCombo", "LBL_BUY_ARCHER_KEY", g_config.buyArcherKey);
            DrawRemoteBuyKey("##BuyWorkerKeyCombo", "LBL_BUY_WORKER_KEY", g_config.buyWorkerKey);
            DrawRemoteBuyKey("##BuyFarmerKeyCombo", "LBL_BUY_FARMER_KEY", g_config.buyFarmerKey);
            DrawRemoteBuyKey("##BuyPikeKeyCombo",   "LBL_BUY_PIKE_KEY",   g_config.buyPikeKey);
            DrawRemoteBuyKey("##BuyBarrelKeyCombo", "LBL_BUY_BARREL_KEY", g_config.buyBarrelKey);
            DrawRemoteBuyKey("##BuyKnightKeyCombo", "LBL_BUY_KNIGHT_KEY", g_config.buyKnightKey);
            DrawRemoteBuyKey("##BuySwordKeyCombo",  "LBL_BUY_SWORD_KEY",  g_config.buySwordKey);

            ImGui::Spacing();
            const char* boulderKeyNames[] = { "Space", "B", "G", "V", "X", "Q", "E", "F6", "F7", "F8", TR("KEY_NONE_OPT") };
            const int   boulderKeyCodes[] = { VK_SPACE, 'B', 'G', 'V', 'X', 'Q', 'E', VK_F6, VK_F7, VK_F8, 0 };
            int curBoulderIdx = 10;
            for (int k = 0; k < 11; ++k) {
                if (boulderKeyCodes[k] == g_config.boulderKey) { curBoulderIdx = k; break; }
            }
            if (DrawLabeledCombo("##BoulderKeyCombo", "LBL_BOULDER_KEY", &curBoulderIdx, boulderKeyNames, 11, 130.0f * scale)) {
                g_config.boulderKey = boulderKeyCodes[curBoulderIdx];
                SaveConfig();
            }

#if KE_ENABLE_MUSIC_HUB
            ImGui::Spacing();
            const char* musicPPKeyNames[] = { TR("KEY_NONE_OPT"), "Media Play/Pause", "P", "F8", "F9", "F10" };
            const int musicPPKeyCodes[]   = { 0, VK_MEDIA_PLAY_PAUSE, 'P', VK_F8, VK_F9, VK_F10 };
            int curMusicPPIdx = 0;
            for (int k = 0; k < 6; k++) {
                if (musicPPKeyCodes[k] == g_config.musicPlayPauseKey) { curMusicPPIdx = k; break; }
            }
            if (DrawLabeledCombo("##MusicPPKeyCombo", "LBL_MUSIC_PLAY_KEY", &curMusicPPIdx, musicPPKeyNames, 6, 155.0f * scale)) {
                g_config.musicPlayPauseKey = musicPPKeyCodes[curMusicPPIdx];
                SaveConfig();
            }

            ImGui::Spacing();
            const char* musicNextKeyNames[] = { TR("KEY_NONE_OPT"), "Media Next", "O", "F9", "F10", "F11" };
            const int musicNextKeyCodes[]   = { 0, VK_MEDIA_NEXT_TRACK, 'O', VK_F9, VK_F10, VK_F11 };
            int curMusicNextIdx = 0;
            for (int k = 0; k < 6; k++) {
                if (musicNextKeyCodes[k] == g_config.musicNextKey) { curMusicNextIdx = k; break; }
            }
            if (DrawLabeledCombo("##MusicNextKeyCombo", "LBL_MUSIC_NEXT_KEY", &curMusicNextIdx, musicNextKeyNames, 6, 155.0f * scale)) {
                g_config.musicNextKey = musicNextKeyCodes[curMusicNextIdx];
                SaveConfig();
            }
#endif

            DrawSectionHeader(TR("SEC_DISPLAY"));
            DrawAlignedTextPlain(TR("TXT_DISPLAY_HINT"));
            SliderFloatSaved(TR("SLD_UI_SCALE"), &g_config.uiScale, 1.0f, 2.5f, "%.2fx", 1.0f);
            SliderFloatSaved(TR("SLD_FONT_SCALE"), &g_config.fontScale, 0.75f, 2.0f, "%.2fx", 1.0f);
            SliderFloatSaved(TR("SLD_TOP_BAR_ALPHA"), &g_config.topBarAlpha, 0.00f, 0.95f, "%.2f", 0.35f);
            if (BeginGrid("SettingsDisplayPresets", 4)) {
                GridCell(0, 4); if (ImGui::Button("1080p (1.0x)",    ImVec2(-FLT_MIN, 28))) { g_config.uiScale = 1.0f; SaveConfig(); }
                GridCell(1, 4); if (ImGui::Button("1440p (1.3x)",    ImVec2(-FLT_MIN, 28))) { g_config.uiScale = 1.3f; SaveConfig(); }
                GridCell(2, 4); if (ImGui::Button("4K (1.8x)",       ImVec2(-FLT_MIN, 28))) { g_config.uiScale = 1.8f; SaveConfig(); }
                GridCell(3, 4); if (ImGui::Button("4K Large (2.2x)", ImVec2(-FLT_MIN, 28))) { g_config.uiScale = 2.2f; SaveConfig(); }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_UPDATES"));
            UpdateInfo upd = GetUpdateInfoCopy();
            DrawAlignedText(ImVec4(0.85f, 0.85f, 0.85f, 1.0f), TR_FMT("UPD_CURRENT_FMT", upd.currentVersion.c_str()).c_str());

            ImVec4 stCol(0.75f, 0.75f, 0.75f, 1.0f);
            std::string stLine;
            switch (upd.state) {
                case UpdateState::Checking:
                    stCol = ImVec4(0.95f, 0.80f, 0.25f, 1.0f);
                    stLine = TR("UPD_STATUS_CHECKING");
                    break;
                case UpdateState::UpToDate:
                    stCol = ImVec4(0.45f, 0.90f, 0.55f, 1.0f);
                    stLine = TR("UPD_STATUS_UPTODATE");
                    break;
                case UpdateState::UpdateAvailable:
                    stCol = ImVec4(0.98f, 0.82f, 0.28f, 1.0f);
                    stLine = TR_FMT("UPD_STATUS_AVAIL_FMT", upd.latestTag.c_str());
                    break;
                case UpdateState::Error:
                    stCol = ImVec4(0.95f, 0.40f, 0.40f, 1.0f);
                    stLine = TR_FMT("UPD_STATUS_ERROR_FMT", upd.errorDetail.empty() ? "unknown" : upd.errorDetail.c_str());
                    break;
                default:
                    stLine = TR("UPD_STATUS_IDLE");
                    break;
            }
            DrawAlignedText(stCol, stLine.c_str());
            ImGui::Spacing();

            if (CheckboxSaved(TR("CHK_UPDATE_STARTUP"), &g_config.checkUpdatesOnStartup)) {
                SaveConfig();
                ToastToggle("CHK_UPDATE_STARTUP", g_config.checkUpdatesOnStartup);
            }

            bool isUpdBusy = (upd.state == UpdateState::Checking);
            if (BeginGrid("UpdateBtns", 2)) {
                GridCell(0, 2);
                if (isUpdBusy) ImGui::BeginDisabled(true);
                if (ImGui::Button(TR("BTN_CHECK_UPDATES"), ImVec2(-FLT_MIN, 32))) {
                    CheckForUpdatesAsync(false);
                }
                if (isUpdBusy) ImGui::EndDisabled();

                GridCell(1, 2);
                if (ImGui::Button(TR("BTN_OPEN_RELEASES"), ImVec2(-FLT_MIN, 32))) {
                    OpenReleasesPageInBrowser();
                }
                ImGui::EndTable();
            }

            DrawSectionHeader(TR("SEC_SAVE_LOAD"));
            DrawAlignedText(ImVec4(0.85f, 0.78f, 0.58f, 1.0f), TR("LBL_PRESETS"));
            auto RefreshAfterPreset = [&]() {
                QueueAction([]() {
                    RefreshWalletCapacity();
                    UpdateBuilderBuffs();
                    if (g_config.instantBuild) UpdateInstantBuild();
                    if (g_config.indestructibleWalls) ApplyIndestructibleWalls();
                });
#if KE_ENABLE_MUSIC_HUB
                SyncMusicSettingsOnMainThread();
#endif
            };
            if (BeginGrid("PresetBtns", 3)) {
                GridCell(0, 3);
                if (ImGui::Button(TR("BTN_PRESET_QOL"), ImVec2(-FLT_MIN, 32))) {
                    ApplyConfigPreset(0);
                    RefreshAfterPreset();
                    AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Success, "%s", TR_RAW("BTN_PRESET_QOL"));
                }
                GridCell(1, 3);
                if (ImGui::Button(TR("BTN_PRESET_SANDBOX"), ImVec2(-FLT_MIN, 32))) {
                    ApplyConfigPreset(1);
                    RefreshAfterPreset();
                    AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Success, "%s", TR_RAW("BTN_PRESET_SANDBOX"));
                }
                GridCell(2, 3);
                if (ImGui::Button(TR("BTN_PRESET_HARDCORE"), ImVec2(-FLT_MIN, 32))) {
                    ApplyConfigPreset(2);
                    RefreshAfterPreset();
                    AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Success, "%s", TR_RAW("BTN_PRESET_HARDCORE"));
                }
                ImGui::EndTable();
            }

            ImGui::Spacing();
            DrawAlignedText(ImVec4(0.85f, 0.78f, 0.58f, 1.0f), TR("LBL_CUSTOM_SLOTS"));
            if (BeginGrid("SlotBtns", 4)) {
                GridCell(0, 4);
                if (ImGui::Button(TR("BTN_SAVE_SLOT1"), ImVec2(-FLT_MIN, 30))) {
                    if (SaveConfigSlot(1)) AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Success, "%s", TR_RAW("BTN_SAVE_SLOT1"));
                }
                GridCell(1, 4);
                bool hasS1 = HasConfigSlot(1);
                if (!hasS1) ImGui::BeginDisabled();
                if (ImGui::Button(TR("BTN_LOAD_SLOT1"), ImVec2(-FLT_MIN, 30))) {
                    if (LoadConfigSlot(1)) {
                        RefreshAfterPreset();
                        AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Info, "%s", TR_RAW("BTN_LOAD_SLOT1"));
                    }
                }
                if (!hasS1) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", TR("TIP_SLOT_EMPTY"));
                }

                GridCell(2, 4);
                if (ImGui::Button(TR("BTN_SAVE_SLOT2"), ImVec2(-FLT_MIN, 30))) {
                    if (SaveConfigSlot(2)) AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Success, "%s", TR_RAW("BTN_SAVE_SLOT2"));
                }
                GridCell(3, 4);
                bool hasS2 = HasConfigSlot(2);
                if (!hasS2) ImGui::BeginDisabled();
                if (ImGui::Button(TR("BTN_LOAD_SLOT2"), ImVec2(-FLT_MIN, 30))) {
                    if (LoadConfigSlot(2)) {
                        RefreshAfterPreset();
                        AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Info, "%s", TR_RAW("BTN_LOAD_SLOT2"));
                    }
                }
                if (!hasS2) {
                    ImGui::EndDisabled();
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("%s", TR("TIP_SLOT_EMPTY"));
                }
                ImGui::EndTable();
            }

            ImGui::Spacing();
            if (BeginGrid("ConfigBtns", 2)) {
                GridCell(0, 2);
                if (ImGui::Button(TR("BTN_SAVE_CONFIG"), ImVec2(-FLT_MIN, 36))) {
                    SaveConfig(true);
                    AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Success, "%s", TR_RAW("TOAST_CONFIG_SAVED"));
                }
                GridCell(1, 2);
                if (ImGui::Button(TR("BTN_LOAD_CONFIG"), ImVec2(-FLT_MIN, 36))) {
                    LoadConfig();
                    RefreshAfterPreset();
                    AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Info, "%s", TR_RAW("TOAST_CONFIG_LOADED"));
                }
                ImGui::EndTable();
            }
        }

        // ── LIVE ACTION LOGS ─────────────────────────────────────────────
        else if (s_activeTab == TAB_IDX_LOGS) {
            DrawTabHeadline(TR("HL_TAB_LOGS"), TR("SUB_TAB_LOGS"));

            DrawSectionHeader(TR("SEC_LIVE_LOGS"));

            static bool s_autoScroll = true;
            static int s_logLevelFilter = 0; // 0=All, 1=Action, 2=Success, 3=Error, 4=Verbose
            static char s_filter[64] = "";

            if (BeginGrid("LogCtrlTop", 3)) {
                GridCell(0, 3);
                CheckboxSaved(TR("CHK_AUTO_SCROLL"), &s_autoScroll);
                GridCell(1, 3);
                if (CheckboxSaved(TR("CHK_VERBOSE_LOGS"), &g_config.verboseLogs)) {
                    SaveConfig();
                    LogVerbose("LOG", "Detailed menu runtime logging enabled");
                }
                GridCell(2, 3);
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::InputTextWithHint("##LogFilter", TR("HNT_FILTER"), s_filter, sizeof(s_filter));
                ImGui::EndTable();
            }
            if (BeginGrid("LogLevelPills", 5)) {
                const char* fltKeys[] = { "LOG_FLT_ALL", "LOG_FLT_ACTION", "LOG_FLT_SUCCESS", "LOG_FLT_ERROR", "LOG_FLT_VERBOSE" };
                for (int i = 0; i < 5; i++) {
                    GridCell(i, 5);
                    bool act = (s_logLevelFilter == i);
                    if (act) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.28f, 0.21f, 0.12f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.94f, 0.75f, 0.15f, 0.90f));
                        ImGui::PushStyleColor(ImGuiCol_Text,   ImVec4(0.98f, 0.82f, 0.25f, 1.0f));
                    }
                    if (ImGui::Button(TR(fltKeys[i]), ImVec2(-FLT_MIN, 24))) {
                        s_logLevelFilter = i;
                    }
                    if (act) ImGui::PopStyleColor(3);
                }
                ImGui::EndTable();
            }
            if (BeginGrid("LogCtrlBtns", 3)) {
                GridCell(0, 3);
                if (ImGui::Button(TR("BTN_CLEAR_LOGS"), ImVec2(-FLT_MIN, 26))) {
                    ClearLogBuffer();
                }
                GridCell(1, 3);
                if (ImGui::Button(TR("BTN_COPY_LOGS"), ImVec2(-FLT_MIN, 26))) {
                    std::vector<LogMessage> logs = GetLogBufferCopy();
                    std::string fullText;
                    for (const auto& entry : logs) {
                        fullText += "[";
                        fullText += entry.time;
                        fullText += "] ";
                        fullText += entry.text;
                        fullText += "\r\n";
                    }
                    ImGui::SetClipboardText(fullText.c_str());
                }
                GridCell(2, 3);
                if (ImGui::Button(TR("BTN_OPEN_LOG_FILE"), ImVec2(-FLT_MIN, 26))) {
                    ShellExecuteA(NULL, "open", GetLogFilePath(), NULL, NULL, SW_SHOWNORMAL);
                }
                ImGui::EndTable();
            }

            std::vector<LogMessage> logList = GetLogBufferCopy();
            int totalEntries = (int)logList.size();
            int shownEntries = 0;
            for (const auto& msg : logList) {
                if (s_logLevelFilter == 1 && msg.type != LogType::Action)  continue;
                if (s_logLevelFilter == 2 && msg.type != LogType::Success) continue;
                if (s_logLevelFilter == 3 && msg.type != LogType::Error)   continue;
                if (s_logLevelFilter == 4 && msg.type != LogType::Verbose) continue;
                if (s_filter[0] != '\0' && !strstr(msg.text, s_filter) && !strstr(msg.time, s_filter)) continue;
                shownEntries++;
            }
            DrawAlignedText(ImVec4(0.65f, 0.65f, 0.65f, 1.0f), TR_FMT("LOG_COUNT_FMT", shownEntries, totalEntries).c_str());
            ImGui::Separator();
            ImGui::Spacing();

            // Render log viewer window
            ImGui::BeginChild("LogViewerScrollingRegion", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);

            for (const auto& msg : logList) {
                if (s_logLevelFilter == 1 && msg.type != LogType::Action)  continue;
                if (s_logLevelFilter == 2 && msg.type != LogType::Success) continue;
                if (s_logLevelFilter == 3 && msg.type != LogType::Error)   continue;
                if (s_logLevelFilter == 4 && msg.type != LogType::Verbose) continue;
                if (s_filter[0] != '\0' && !strstr(msg.text, s_filter) && !strstr(msg.time, s_filter)) {
                    continue;
                }

                // Color code entry
                ImVec4 color(0.85f, 0.85f, 0.85f, 1.0f); // Default Info: light gray
                const char* badge = "[INFO]";
                if (msg.type == LogType::Success) {
                    color = ImVec4(0.35f, 0.95f, 0.45f, 1.0f); // Green
                    badge = "[SUCCESS]";
                } else if (msg.type == LogType::Error) {
                    color = ImVec4(0.95f, 0.35f, 0.35f, 1.0f); // Red
                    badge = "[FAILED]";
                } else if (msg.type == LogType::Action) {
                    color = ImVec4(0.95f, 0.80f, 0.25f, 1.0f); // Gold / Yellow
                    badge = "[ACTION]";
                } else if (msg.type == LogType::Verbose) {
                    color = ImVec4(0.45f, 0.85f, 1.00f, 1.0f); // Cyan / Detail
                    badge = "[DETAIL]";
                }

                ImGui::TextColored(ImVec4(0.55f, 0.55f, 0.55f, 1.0f), "[%s]", msg.time);
                ImGui::SameLine();
                ImGui::TextColored(color, "%s", badge);
                ImGui::SameLine();
                ImGui::TextColored(color, "%s", msg.text);
            }

            if (s_autoScroll && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
                ImGui::SetScrollHereY(1.0f);
            }

            ImGui::EndChild();
        }

        ImGui::EndChild();
    };

        if (IsRTL()) {
            float avail = ImGui::GetContentRegionAvail().x;
            float spacing = ImGui::GetStyle().ItemSpacing.x;
            float contentW = avail - sidebarWidth - spacing;
            if (contentW < 100.0f) contentW = 100.0f;
            RenderContent(contentW);
            ImGui::SameLine();
            RenderSidebar();
        } else {
            RenderSidebar();
            ImGui::SameLine();
            RenderContent(0.0f);
        }
    }
    ImGui::End();

    ImGui::PopFont();
    CheckDeferredConfigSave();
}
