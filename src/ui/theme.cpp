#include "imgui.h"

void ApplyCustomTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;

    style.WindowRounding    = 4.0f;
    style.FrameRounding     = 3.0f;
    style.PopupRounding     = 4.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding      = 2.0f;
    style.TabRounding       = 3.0f;

    style.WindowBorderSize  = 1.5f;
    style.FrameBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;

    style.WindowPadding     = ImVec2(10.0f, 10.0f);
    style.FramePadding      = ImVec2(8.0f, 5.0f);
    style.ItemSpacing       = ImVec2(8.0f, 6.0f);
    style.ItemInnerSpacing  = ImVec2(6.0f, 6.0f);

    // Optimized Royal Medieval Palette (High-contrast Gold, Amber, Crisp Parchment & Obsidian Wood)
    const ImVec4 C_BG          = ImVec4(0.045f, 0.038f, 0.030f, 0.98f); // Deep obsidian background
    const ImVec4 C_SIDEBAR     = ImVec4(0.065f, 0.055f, 0.042f, 1.00f); // Dark timber sidebar
    const ImVec4 C_CARD        = ImVec4(0.085f, 0.072f, 0.055f, 1.00f); // High-contrast content panel
    const ImVec4 C_BORDER      = ImVec4(0.680f, 0.520f, 0.220f, 0.90f); // Radiant antique gold border
    const ImVec4 C_GOLD        = ImVec4(0.980f, 0.800f, 0.180f, 1.00f); // Pure Kingdom Gold
    const ImVec4 C_GOLD_DIM    = ImVec4(0.740f, 0.600f, 0.240f, 1.00f); // Dimmed Gold
    const ImVec4 C_AMBER       = ImVec4(1.000f, 0.650f, 0.150f, 1.00f); // Vibrant Amber Accent
    const ImVec4 C_TEXT        = ImVec4(0.980f, 0.960f, 0.900f, 1.00f); // Crisp Warm Parchment
    const ImVec4 C_TEXT_DIM    = ImVec4(0.650f, 0.600f, 0.520f, 1.00f); // Muted Parchment
    const ImVec4 C_BTN         = ImVec4(0.200f, 0.165f, 0.120f, 1.00f); // Distinct Wood Button
    const ImVec4 C_BTN_HOT     = ImVec4(0.320f, 0.255f, 0.160f, 1.00f); // Hovered Button (Gold sheen)
    const ImVec4 C_BTN_ACTIVE  = ImVec4(0.440f, 0.350f, 0.200f, 1.00f); // Active Button
    const ImVec4 C_FRAME       = ImVec4(0.120f, 0.100f, 0.075f, 0.95f); // Frame background
    const ImVec4 C_FRAME_HOT   = ImVec4(0.220f, 0.180f, 0.120f, 1.00f); // Frame hovered

    colors[ImGuiCol_Text]                  = C_TEXT;
    colors[ImGuiCol_TextDisabled]          = C_TEXT_DIM;
    colors[ImGuiCol_WindowBg]              = C_BG;
    colors[ImGuiCol_ChildBg]               = C_CARD;
    colors[ImGuiCol_PopupBg]               = ImVec4(0.080f, 0.068f, 0.050f, 0.98f);
    colors[ImGuiCol_Border]                = C_BORDER;
    colors[ImGuiCol_BorderShadow]          = ImVec4(0.00f, 0.00f, 0.00f, 0.50f);
    colors[ImGuiCol_FrameBg]               = C_FRAME;
    colors[ImGuiCol_FrameBgHovered]        = C_FRAME_HOT;
    colors[ImGuiCol_FrameBgActive]         = ImVec4(0.280f, 0.220f, 0.140f, 1.00f);
    colors[ImGuiCol_TitleBg]               = C_SIDEBAR;
    colors[ImGuiCol_TitleBgActive]         = ImVec4(0.140f, 0.115f, 0.080f, 1.00f);
    colors[ImGuiCol_MenuBarBg]             = C_SIDEBAR;
    colors[ImGuiCol_ScrollbarBg]           = ImVec4(0.060f, 0.050f, 0.035f, 0.70f);
    colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.350f, 0.280f, 0.160f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered]  = C_GOLD_DIM;
    colors[ImGuiCol_ScrollbarGrabActive]   = C_GOLD;
    colors[ImGuiCol_CheckMark]             = C_GOLD;
    colors[ImGuiCol_SliderGrab]            = C_GOLD;
    colors[ImGuiCol_SliderGrabActive]      = C_AMBER;
    colors[ImGuiCol_Button]                = C_BTN;
    colors[ImGuiCol_ButtonHovered]         = C_BTN_HOT;
    colors[ImGuiCol_ButtonActive]          = C_BTN_ACTIVE;
    colors[ImGuiCol_Header]                = ImVec4(0.220f, 0.175f, 0.115f, 1.00f);
    colors[ImGuiCol_HeaderHovered]         = ImVec4(0.320f, 0.255f, 0.160f, 1.00f);
    colors[ImGuiCol_HeaderActive]          = ImVec4(0.400f, 0.320f, 0.190f, 1.00f);
    colors[ImGuiCol_Separator]             = C_BORDER;
    colors[ImGuiCol_Tab]                   = C_BTN;
    colors[ImGuiCol_TabHovered]            = C_BTN_HOT;
    colors[ImGuiCol_TabActive]             = ImVec4(0.280f, 0.220f, 0.140f, 1.00f);
    colors[ImGuiCol_TabUnfocused]          = ImVec4(0.120f, 0.100f, 0.075f, 1.00f);
    colors[ImGuiCol_TabUnfocusedActive]    = ImVec4(0.200f, 0.165f, 0.120f, 1.00f);
}

