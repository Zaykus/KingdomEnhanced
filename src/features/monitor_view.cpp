#include "monitor_view.h"
#include "monitor_data.h"
#include "monitor_reader.h"
#include "monitor_catalog.h"
#include "poi_locale.h"
#include "arabic_shaper.h"
#include "config.h"
#include "fonts.h"
#include "i18n.h"
#include "il2cpp.h"
#include "imgui.h"
#include <cstdio>
#include <string>
#include <vector>
#include <algorithm>

static int s_subTab = 0; // 0=Demographics, 1=POIs, 2=Catalog, 3=Tactical, 4=Preferences
static char s_poiFilter[64] = "";
static char s_catalogFilter[64] = "";
static int s_selectedCatalogIdx = 0;

static void TextRightAlignedIfRTL(const std::string& str, const ImVec4* col = nullptr) {
    if (IsRTL()) {
        float avail = ImGui::GetContentRegionAvail().x;
        float startX = ImGui::GetCursorPosX();
        float w = ImGui::CalcTextSize(str.c_str()).x;
        if (w < avail) ImGui::SetCursorPosX(startX + avail - w);
    }
    if (col) ImGui::TextColored(*col, "%s", str.c_str());
    else ImGui::TextUnformatted(str.c_str());
}

static void TextWrappedRTL(const std::string& rawText, const ImVec4* col = nullptr) {
    if (!IsRTL()) {
        if (col) ImGui::TextColored(*col, "%s", rawText.c_str());
        else ImGui::TextWrapped("%s", rawText.c_str());
        return;
    }
    float availW = ImGui::GetContentRegionAvail().x;
    if (availW <= 10.0f) availW = 200.0f;
    std::vector<std::string> words;
    size_t start = 0;
    while (start < rawText.size()) {
        size_t nextSpace = rawText.find_first_of(" \t\n", start);
        if (nextSpace == std::string::npos) {
            words.push_back(rawText.substr(start));
            break;
        }
        if (nextSpace > start) {
            words.push_back(rawText.substr(start, nextSpace - start));
        }
        if (rawText[nextSpace] == '\n') {
            words.push_back("\n");
        }
        start = nextSpace + 1;
    }

    std::string currentLine = "";
    for (const auto& w : words) {
        if (w == "\n") {
            if (!currentLine.empty()) {
                TextRightAlignedIfRTL(ShapeDynamic(currentLine), col);
                currentLine.clear();
            }
            continue;
        }
        std::string testLine = currentLine.empty() ? w : (currentLine + " " + w);
        std::string shapedTest = ShapeDynamic(testLine);
        if (ImGui::CalcTextSize(shapedTest.c_str()).x > availW && !currentLine.empty()) {
            TextRightAlignedIfRTL(ShapeDynamic(currentLine), col);
            currentLine = w;
        } else {
            currentLine = testLine;
        }
    }
    if (!currentLine.empty()) {
        TextRightAlignedIfRTL(ShapeDynamic(currentLine), col);
    }
}

static bool MonitorCheckbox(const char* label, bool* v) {
    if (!IsRTL()) {
        return ImGui::Checkbox(label, v);
    }
    float startX = ImGui::GetCursorPosX();
    float avail = ImGui::GetContentRegionAvail().x;
    float boxW = ImGui::GetFrameHeight();
    float inner = ImGui::GetStyle().ItemInnerSpacing.x;
    float labelW = ImGui::CalcTextSize(label).x;
    float textX = startX + std::max(0.0f, avail - boxW - inner - labelW);
    ImGui::AlignTextToFramePadding();
    ImGui::SetCursorPosX(textX);
    ImGui::TextUnformatted(label);
    ImGui::SameLine();
    ImGui::SetCursorPosX(startX + std::max(0.0f, avail - boxW));
    char idBuf[256];
    snprintf(idBuf, sizeof(idBuf), "##monchk_%s", label);
    return ImGui::Checkbox(idBuf, v);
}

static const char* TranslateMountRaw(const std::string& m) {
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
}

static void DrawSectionHeader(const char* title) {
    ImGui::Spacing();
    char hdr[256];
    snprintf(hdr, sizeof(hdr), "=== %s ===", title);
    ImVec4 goldCol(0.95f, 0.80f, 0.25f, 1.0f);
    TextRightAlignedIfRTL(hdr, &goldCol);
    ImGui::Separator();
    ImGui::Spacing();
}

void RenderMonitorControlCenterTab() {
    MonitorSnapshot snap = GetMonitorSnapshotCopy();

    float scale = g_config.uiScale;
    if (scale < 0.75f || scale > 2.5f) scale = 1.0f;
    bool rtl = IsRTL();

    // Sub-Navigation Bar (RTL reverses visual tab order so tab 0 starts on right)
    const char* subTabs[] = {
        TR("SUB_DEMOGRAPHICS"),
        TR("SUB_POIS"),
        TR("SUB_CATALOG"),
        TR("SUB_RADAR"),
        TR("SUB_PREFS")
    };

    float subBtnW = 120.0f * scale;
    float subBtnSpacing = ImGui::GetStyle().ItemSpacing.x;
    if (rtl) {
        float totalRowW = 5.0f * subBtnW + 4.0f * subBtnSpacing;
        float avail = ImGui::GetContentRegionAvail().x;
        if (avail > totalRowW) {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail - totalRowW));
        }
    }

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.15f, 0.20f, 0.9f));
    for (int idx = 0; idx < 5; idx++) {
        int i = rtl ? (4 - idx) : idx;
        bool isActive = (s_subTab == i);
        if (isActive) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.20f, 0.10f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text,   ImVec4(0.95f, 0.80f, 0.25f, 1.0f));
        }
        if (ImGui::Button(subTabs[i], ImVec2(subBtnW, 30.0f * scale))) {
            s_subTab = i;
        }
        if (isActive) {
            ImGui::PopStyleColor(2);
        }
        if (idx < 4) ImGui::SameLine();
    }
    ImGui::PopStyleColor();

    ImGui::Separator();
    ImGui::Spacing();

    // ── SUB-PAGE 0: DEMOGRAPHICS & KINGDOM STATUS ───────────────────────────
    if (s_subTab == 0) {
        DrawSectionHeader(TR("SEC_REIGN_TIME"));

        const char* seasonRaw = (snap.season == SeasonType::Summer) ? TR_RAW("SEASON_SUMMER") :
                                (snap.season == SeasonType::Autumn) ? TR_RAW("SEASON_AUTUMN") :
                                (snap.season == SeasonType::Winter) ? TR_RAW("SEASON_WINTER") : TR_RAW("SEASON_SPRING");

        const char* techRaw = snap.ironUnlocked ? TR_RAW("TECH_IRON") : (snap.stoneUnlocked ? TR_RAW("TECH_STONE") : TR_RAW("TECH_WOOD"));

        ImVec4 cGold(0.95f, 0.80f, 0.25f, 1.0f);
        ImVec4 cCyan(0.40f, 0.90f, 1.0f, 1.0f);
        ImVec4 cGreen(0.50f, 1.0f, 0.50f, 1.0f);
        ImVec4 cAmber(1.0f, 0.85f, 0.30f, 1.0f);

        ImGui::Columns(4, "ReignCol", false);
        if (rtl) {
            TextRightAlignedIfRTL(TR_FMT("LBL_TECH", techRaw), &cAmber);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_SEASON", seasonRaw), &cGreen);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_DAY", snap.day), &cCyan);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_ISLAND", snap.island), &cGold);
        } else {
            TextRightAlignedIfRTL(TR_FMT("LBL_ISLAND", snap.island), &cGold);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_DAY", snap.day), &cCyan);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_SEASON", seasonRaw), &cGreen);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_TECH", techRaw), &cAmber);
        }
        ImGui::Columns(1);

        DrawSectionHeader(TR("SEC_POP_CENSUS"));
        auto DrawMilitaryCol = [&]() {
            TextRightAlignedIfRTL(TR_FMT("LBL_KNIGHTS", snap.knights));
            char subKnights[256];
            snprintf(subKnights, sizeof(subKnights), "%s: %d  |  %s: %d", TR_RAW("UNIT_SQUIRE"), snap.squires, TR_RAW("UNIT_KNIGHT"), snap.promotedKnights);
            std::string subStr = rtl ? ShapeDynamic(subKnights) : ("  " + std::string(subKnights));
            ImVec4 dimCol = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
            TextRightAlignedIfRTL(subStr, &dimCol);
            if (snap.pikemen > 0) TextRightAlignedIfRTL(TR_FMT("LBL_PIKEMEN", snap.pikemen));
            if (snap.ninjas > 0) TextRightAlignedIfRTL(TR_FMT("LBL_NINJAS", snap.ninjas));
            if (snap.berserkers > 0) TextRightAlignedIfRTL(TR_FMT("LBL_BERSERKERS", snap.berserkers));
            if (snap.javelinThrowers > 0) TextRightAlignedIfRTL(TR_FMT("LBL_JAVELINS", snap.javelinThrowers));
            if (snap.pikemen == 0 && snap.ninjas == 0 && snap.berserkers == 0 && snap.javelinThrowers == 0) {
                TextRightAlignedIfRTL(TR_FMT("LBL_PIKEMEN", 0));
            }
            ImVec4 cOrange(1.0f, 0.70f, 0.30f, 1.0f);
            TextRightAlignedIfRTL(TR_FMT("LBL_VAGRANTS", snap.vagrants), &cOrange);
        };
        auto DrawCivilianCol = [&]() {
            TextRightAlignedIfRTL(TR_FMT("LBL_TOTAL_CIT", snap.totalCitizens));
            TextRightAlignedIfRTL(TR_FMT("LBL_PEASANTS", snap.peasants));
            TextRightAlignedIfRTL(TR_FMT("LBL_ARCHERS", snap.archers));
            TextRightAlignedIfRTL(TR_FMT("LBL_BUILDERS", snap.builders));
            TextRightAlignedIfRTL(TR_FMT("LBL_FARMERS", snap.farmers));
        };

        ImGui::Columns(2, "PopCol", true);
        if (rtl) {
            DrawMilitaryCol();
            ImGui::NextColumn();
            DrawCivilianCol();
        } else {
            DrawCivilianCol();
            ImGui::NextColumn();
            DrawMilitaryCol();
        }
        ImGui::Columns(1);

        DrawSectionHeader(TR("SEC_FORTIFICATIONS"));
        ImGui::Columns(2, "FortCol", false);
        if (rtl) {
            TextRightAlignedIfRTL(TR_FMT("LBL_WEST_WALL", snap.wallAlert.leftX));
            TextRightAlignedIfRTL(TR_FMT("LBL_EAST_WALL", snap.wallAlert.rightX));
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_WALLS", snap.standingWalls));
            TextRightAlignedIfRTL(TR_FMT("LBL_PORTALS", snap.intactPortals));
        } else {
            TextRightAlignedIfRTL(TR_FMT("LBL_WALLS", snap.standingWalls));
            TextRightAlignedIfRTL(TR_FMT("LBL_PORTALS", snap.intactPortals));
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_WEST_WALL", snap.wallAlert.leftX));
            TextRightAlignedIfRTL(TR_FMT("LBL_EAST_WALL", snap.wallAlert.rightX));
        }
        ImGui::Columns(1);

        DrawSectionHeader(TR("SEC_MONARCH_STATUS"));
        ImVec4 cCoins(0.95f, 0.85f, 0.25f, 1.0f);
        ImVec4 cGems(0.40f, 0.95f, 0.40f, 1.0f);
        ImVec4 cSteed(0.70f, 0.85f, 1.0f, 1.0f);
        const char* mountRaw = TranslateMountRaw(snap.player.mountName);
        ImGui::Columns(2, "MonarchCol", false);
        if (rtl) {
            TextRightAlignedIfRTL(TR_FMT("LBL_STEED", mountRaw), &cSteed);
            TextRightAlignedIfRTL(TR_FMT("LBL_STAMINA_FED", snap.player.stamina * 100.0f, snap.player.fedTime), &cSteed);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_WALLET_COINS", snap.player.coins), &cCoins);
            TextRightAlignedIfRTL(TR_FMT("LBL_POUCH_GEMS", snap.player.gems), &cGems);
        } else {
            TextRightAlignedIfRTL(TR_FMT("LBL_WALLET_COINS", snap.player.coins), &cCoins);
            TextRightAlignedIfRTL(TR_FMT("LBL_POUCH_GEMS", snap.player.gems), &cGems);
            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_STEED", mountRaw), &cSteed);
            TextRightAlignedIfRTL(TR_FMT("LBL_STAMINA_FED", snap.player.stamina * 100.0f, snap.player.fedTime), &cSteed);
        }
        ImGui::Columns(1);
    }

    // ── SUB-PAGE 1: ISLAND POI DIRECTORY & TELEPORT ──────────────────────────
    else if (s_subTab == 1) {
        DrawSectionHeader(TR("SEC_ISLAND_POIS"));

        if (rtl) {
            ImGui::InputText("##POISearch", s_poiFilter, sizeof(s_poiFilter));
            ImGui::SameLine();
            ImGui::TextUnformatted(TR("LBL_SEARCH_FILTER"));
        } else {
            ImGui::InputText(TR("LBL_SEARCH_FILTER"), s_poiFilter, sizeof(s_poiFilter));
        }
        ImGui::Spacing();

        if (ImGui::BeginTable("POITable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, 360.0f * scale))) {
            if (rtl) {
                ImGui::TableSetupColumn(TR("TH_ACTION"), ImGuiTableColumnFlags_WidthFixed, 100.0f * scale);
                ImGui::TableSetupColumn(TR("TH_DISTANCE"), ImGuiTableColumnFlags_WidthFixed, 90.0f * scale);
                ImGui::TableSetupColumn(TR("TH_COORD_X"), ImGuiTableColumnFlags_WidthFixed, 80.0f * scale);
                ImGui::TableSetupColumn(TR("TH_CATEGORY"), ImGuiTableColumnFlags_WidthFixed, 110.0f * scale);
                ImGui::TableSetupColumn(TR("TH_NAME"), ImGuiTableColumnFlags_WidthStretch);
            } else {
                ImGui::TableSetupColumn(TR("TH_NAME"), ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn(TR("TH_CATEGORY"), ImGuiTableColumnFlags_WidthFixed, 100.0f * scale);
                ImGui::TableSetupColumn(TR("TH_COORD_X"), ImGuiTableColumnFlags_WidthFixed, 80.0f * scale);
                ImGui::TableSetupColumn(TR("TH_DISTANCE"), ImGuiTableColumnFlags_WidthFixed, 90.0f * scale);
                ImGui::TableSetupColumn(TR("TH_ACTION"), ImGuiTableColumnFlags_WidthFixed, 100.0f * scale);
            }
            ImGui::TableHeadersRow();

            int idCounter = 0;
            for (const auto& pt : snap.points) {
                idCounter++;
                std::string rawLocName = (GetLanguage() == Lang::Chinese && !pt.nameZh.empty()) ? pt.nameZh :
                                         (GetLanguage() == Lang::Korean && !pt.nameKo.empty()) ? pt.nameKo :
                                         (rtl) ? FormatLocalizedPOIName(pt.name, false) : pt.name;
                if (s_poiFilter[0] != '\0') {
                    std::string lowerName = pt.name;
                    std::string lowerLoc = rawLocName;
                    std::string lowerFilter = s_poiFilter;
                    std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);
                    std::transform(lowerFilter.begin(), lowerFilter.end(), lowerFilter.begin(), ::tolower);
                    if (lowerName.find(lowerFilter) == std::string::npos && lowerLoc.find(s_poiFilter) == std::string::npos) continue;
                }

                float dist = std::abs(pt.x - snap.player.x);
                std::string displayName = rtl ? ShapeDynamic(rawLocName) : rawLocName;
                const char* catStr = (pt.category == MonitorPointCategory::Building) ? TR("CAT_BUILDING") :
                                     (pt.category == MonitorPointCategory::Camp) ? TR("CAT_CAMP") :
                                     (pt.category == MonitorPointCategory::Enemy) ? TR("CAT_ENEMY") :
                                     (pt.category == MonitorPointCategory::Mount) ? TR("CAT_MOUNT") : TR("CAT_SPECIAL");
                char btnId[160];
                snprintf(btnId, sizeof(btnId), "%s##%d", TR("BTN_TELEPORT"), idCounter);

                ImGui::TableNextRow();
                if (rtl) {
                    ImGui::TableSetColumnIndex(0);
                    if (ImGui::Button(btnId)) TeleportMonarchTo(pt.x);

                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%.1fm", dist);

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.1f", pt.x);

                    ImGui::TableSetColumnIndex(3);
                    TextRightAlignedIfRTL(catStr);

                    ImGui::TableSetColumnIndex(4);
                    TextRightAlignedIfRTL(displayName);
                } else {
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextUnformatted(displayName.c_str());

                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(catStr);

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.1f", pt.x);

                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%.1fm", dist);

                    ImGui::TableSetColumnIndex(4);
                    if (ImGui::Button(btnId)) TeleportMonarchTo(pt.x);
                }
            }
            ImGui::EndTable();
        }
    }

    // ── SUB-PAGE 2: ILLUSTRATED ENCYCLOPEDIA (CATALOG) ───────────────────────
    else if (s_subTab == 2) {
        DrawSectionHeader(TR("SEC_ENCYCLOPEDIA"));

        const auto& allEntries = GetCatalogEntries();

        auto RenderCatalogListCol = [&]() {
            if (rtl) {
                ImGui::InputText("##CatalogSearch", s_catalogFilter, sizeof(s_catalogFilter));
                ImGui::SameLine();
                ImGui::TextUnformatted(TR("LBL_SEARCH_FILTER"));
            } else {
                ImGui::InputText(TR("LBL_SEARCH_FILTER"), s_catalogFilter, sizeof(s_catalogFilter));
            }
            ImGui::Spacing();

            ImGui::BeginChild("CatalogList", ImVec2(0, 360.0f * scale), true);
            for (size_t i = 0; i < allEntries.size(); i++) {
                const auto& e = allEntries[i];

                if (s_catalogFilter[0] != '\0') {
                    std::string lName = e.name;
                    std::string lKey = e.key;
                    std::string lFilter = s_catalogFilter;
                    std::transform(lName.begin(), lName.end(), lName.begin(), ::tolower);
                    std::transform(lKey.begin(), lKey.end(), lKey.begin(), ::tolower);
                    std::transform(lFilter.begin(), lFilter.end(), lFilter.begin(), ::tolower);
                    if (lName.find(lFilter) == std::string::npos && lKey.find(lFilter) == std::string::npos) {
                        continue;
                    }
                }

                bool isSelected = (s_selectedCatalogIdx == (int)i);
                char itemTitle[256];
                if (rtl) {
                    std::string arCat = !e.categoryAr.empty() ? e.categoryAr : TranslatePOIToArabic(e.category);
                    std::string arName = !e.nameAr.empty() ? e.nameAr : TranslatePOIToArabic(e.name);
                    snprintf(itemTitle, sizeof(itemTitle), "[%s] %s##cat_%zu", arCat.c_str(), arName.c_str(), i);
                    std::string shapedTitle = ShapeDynamic(itemTitle);
                    if (ImGui::Selectable(shapedTitle.c_str(), isSelected)) {
                        s_selectedCatalogIdx = (int)i;
                    }
                } else {
                    const char* entryName = (GetLanguage() == Lang::Chinese && !e.nameZh.empty()) ? e.nameZh.c_str() :
                                            (GetLanguage() == Lang::Korean && !e.nameKo.empty()) ? e.nameKo.c_str() : e.name.c_str();
                    const char* entryCat = (GetLanguage() == Lang::Chinese && !e.categoryZh.empty()) ? e.categoryZh.c_str() :
                                           (GetLanguage() == Lang::Korean && !e.categoryKo.empty()) ? e.categoryKo.c_str() : e.category.c_str();
                    snprintf(itemTitle, sizeof(itemTitle), "[%s] %s##cat_%zu", entryCat, entryName, i);
                    if (ImGui::Selectable(itemTitle, isSelected)) {
                        s_selectedCatalogIdx = (int)i;
                    }
                }
            }
            ImGui::EndChild();
        };

        auto RenderCatalogDetailsCol = [&]() {
            if (s_selectedCatalogIdx >= 0 && s_selectedCatalogIdx < (int)allEntries.size()) {
                const auto& cur = allEntries[s_selectedCatalogIdx];

                if (GetLanguage() == Lang::Chinese) {
                    ImGui::TextColored(ImVec4(0.95f, 0.80f, 0.25f, 1.0f), "%s (%s)", cur.nameZh.c_str(), cur.name.c_str());
                    ImGui::TextColored(ImVec4(0.60f, 0.75f, 0.90f, 1.0f), "%s: %s", TR("TH_CATEGORY"), cur.categoryZh.c_str());
                } else if (GetLanguage() == Lang::Korean) {
                    ImGui::TextColored(ImVec4(0.95f, 0.80f, 0.25f, 1.0f), "%s (%s)", cur.nameKo.c_str(), cur.name.c_str());
                    ImGui::TextColored(ImVec4(0.60f, 0.75f, 0.90f, 1.0f), "%s: %s", TR("TH_CATEGORY"), cur.categoryKo.c_str());
                } else if (rtl) {
                    std::string arName = !cur.nameAr.empty() ? cur.nameAr : TranslatePOIToArabic(cur.name);
                    std::string titleRaw = (arName != cur.name) ? (arName + " (" + cur.name + ")") : cur.name;
                    ImVec4 cTitle(0.95f, 0.80f, 0.25f, 1.0f);
                    TextRightAlignedIfRTL(ShapeDynamic(titleRaw), &cTitle);
                    std::string catName = !cur.categoryAr.empty() ? cur.categoryAr : TranslatePOIToArabic(cur.category);
                    std::string catRaw = std::string(TR_RAW("TH_CATEGORY")) + ": " + catName;
                    ImVec4 cCat(0.60f, 0.75f, 0.90f, 1.0f);
                    TextRightAlignedIfRTL(ShapeDynamic(catRaw), &cCat);
                } else {
                    ImGui::TextColored(ImVec4(0.95f, 0.80f, 0.25f, 1.0f), "%s", cur.name.c_str());
                    ImGui::TextColored(ImVec4(0.60f, 0.75f, 0.90f, 1.0f), "%s: %s", TR("TH_CATEGORY"), cur.category.c_str());
                }
                ImGui::Separator();
                ImGui::Spacing();

                ImVec4 cWhite(1.0f, 1.0f, 1.0f, 1.0f);
                TextRightAlignedIfRTL(TR("LBL_OVERVIEW"), &cWhite);
                if (GetLanguage() == Lang::Chinese) {
                    ImGui::TextWrapped("%s", cur.descriptionZh.c_str());
                } else if (GetLanguage() == Lang::Korean) {
                    ImGui::TextWrapped("%s", cur.descriptionKo.c_str());
                } else if (rtl) {
                    const std::string& desc = !cur.descriptionAr.empty() ? cur.descriptionAr : cur.description;
                    TextWrappedRTL(desc);
                } else {
                    ImGui::TextWrapped("%s", cur.description.c_str());
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImVec4 cAdvice(0.30f, 0.95f, 0.40f, 1.0f);
                TextRightAlignedIfRTL(TR("LBL_TACTICAL_GUIDE"), &cAdvice);
                if (GetLanguage() == Lang::Chinese) {
                    ImGui::TextWrapped("%s", cur.adviceZh.c_str());
                } else if (GetLanguage() == Lang::Korean) {
                    ImGui::TextWrapped("%s", cur.adviceKo.c_str());
                } else if (rtl) {
                    const std::string& adv = !cur.adviceAr.empty() ? cur.adviceAr : cur.advice;
                    TextWrappedRTL(adv);
                } else {
                    ImGui::TextWrapped("%s", cur.advice.c_str());
                }
            }
        };

        ImGui::Columns(2, "CatCols", true);
        if (rtl) {
            float availW = ImGui::GetContentRegionAvail().x;
            float leftW = std::max(240.0f * scale, availW - 260.0f * scale);
            ImGui::SetColumnWidth(0, leftW);
            RenderCatalogDetailsCol();
            ImGui::NextColumn();
            RenderCatalogListCol();
        } else {
            ImGui::SetColumnWidth(0, 260.0f * scale);
            RenderCatalogListCol();
            ImGui::NextColumn();
            RenderCatalogDetailsCol();
        }
        ImGui::Columns(1);
    }

    // ── SUB-PAGE 3: TACTICAL & DEFENSE RADAR ──────────────────────────────────
    else if (s_subTab == 3) {
        DrawSectionHeader(TR("SEC_RADAR_DEFENSE"));

        ImGui::Columns(2, "WallCols", false);
        if (rtl) {
            TextRightAlignedIfRTL(TR_FMT("LBL_EAST_OUTER", snap.wallAlert.rightX));
            ImGui::ProgressBar(snap.wallAlert.rightHpPct, ImVec2(-1.0f, 20.0f * scale), snap.wallAlert.rightBreached ? TR("STA_BREACHED") : TR("STA_SECURE"));

            ImGui::NextColumn();
            TextRightAlignedIfRTL(TR_FMT("LBL_WEST_OUTER", snap.wallAlert.leftX));
            ImGui::ProgressBar(snap.wallAlert.leftHpPct, ImVec2(-1.0f, 20.0f * scale), snap.wallAlert.leftBreached ? TR("STA_BREACHED") : TR("STA_SECURE"));
        } else {
            ImGui::TextUnformatted(TR_FMT("LBL_WEST_OUTER", snap.wallAlert.leftX).c_str());
            ImGui::ProgressBar(snap.wallAlert.leftHpPct, ImVec2(240.0f * scale, 20.0f * scale), snap.wallAlert.leftBreached ? TR("STA_BREACHED") : TR("STA_SECURE"));

            ImGui::NextColumn();
            ImGui::TextUnformatted(TR_FMT("LBL_EAST_OUTER", snap.wallAlert.rightX).c_str());
            ImGui::ProgressBar(snap.wallAlert.rightHpPct, ImVec2(240.0f * scale, 20.0f * scale), snap.wallAlert.rightBreached ? TR("STA_BREACHED") : TR("STA_SECURE"));
        }
        ImGui::Columns(1);

        DrawSectionHeader(TR("SEC_GREED_RADAR"));
        if (snap.enemyClusters.empty()) {
            ImVec4 cOk(0.40f, 0.90f, 0.40f, 1.0f);
            TextRightAlignedIfRTL(TR("MSG_RADAR_CLEAR"), &cOk);
        } else {
            ImVec4 cDanger(1.0f, 0.35f, 0.35f, 1.0f);
            for (size_t i = 0; i < snap.enemyClusters.size(); i++) {
                const auto& ec = snap.enemyClusters[i];
                const char* dirRaw = (ec.direction < 0) ? TR_RAW("DIR_W_TO_E") : TR_RAW("DIR_E_TO_W");
                TextRightAlignedIfRTL(
                    TR_FMT("RADAR_CLUSTER_FMT", (int)i + 1, ec.totalCount, ec.x, ec.distance, dirRaw),
                    &cDanger);
            }
        }

        DrawSectionHeader(TR("SEC_LABOR_DIAG"));
        if (snap.laborAlert.shortageActive) {
            ImVec4 cWarn(1.0f, 0.40f, 0.20f, 1.0f);
            TextRightAlignedIfRTL(TR_FMT("ALERT_WARNING_TAG", TR("ALERT_NO_BUILDERS")), &cWarn);
        } else {
            ImVec4 cOk(0.40f, 0.90f, 0.40f, 1.0f);
            TextRightAlignedIfRTL(TR("MSG_LABOR_OK"), &cOk);
        }
    }

    // ── SUB-PAGE 4: MONITOR PREFERENCES & HUD CONTROLS ───────────────────────
    else if (s_subTab == 4) {
        DrawSectionHeader(TR("SEC_HUD_CONTROLS"));

        extern bool g_showKingdomCard;
        extern bool g_showAlertsBanner;
        extern bool g_showProximityInspector;

        auto ToastToggle = [](const char* rawKey, bool state) {
            AddToast(TR_RAW("TOAST_MOD_TAG"), state ? LogType::Success : LogType::Info,
                     "%s", TR_FMT("TOAST_TOGGLE_FMT", TR_RAW(rawKey), TR_RAW(state ? "STATE_ON" : "STATE_OFF")).c_str());
        };

        if (MonitorCheckbox(TR("CHK_KINGDOM_CARD"), &g_showKingdomCard)) {
            ToastToggle("CHK_KINGDOM_CARD", g_showKingdomCard);
        }
        if (MonitorCheckbox(TR("CHK_TOP_BAR_HUD"), &g_config.showTopBarHud)) {
            MarkConfigDirty();
            ToastToggle("CHK_TOP_BAR_HUD", g_config.showTopBarHud);
        }
        if (rtl) {
            float avail = ImGui::GetContentRegionAvail().x;
            float startX = ImGui::GetCursorPosX();
            float sldW = std::min(220.0f * scale, avail * 0.45f);
            ImGui::SetNextItemWidth(sldW);
            if (ImGui::SliderFloat("##TopBarAlphaMon", &g_config.topBarAlpha, 0.0f, 0.95f, "%.2f")) {
                MarkConfigDirty();
            }
            ImGui::SameLine();
            const char* lbl = TR("SLD_TOP_BAR_ALPHA");
            float lblW = ImGui::CalcTextSize(lbl).x;
            if (avail > sldW + lblW + 16.0f) {
                ImGui::SetCursorPosX(startX + avail - lblW);
            }
            ImGui::TextUnformatted(lbl);
        } else {
            ImGui::SetNextItemWidth(220.0f * scale);
            if (ImGui::SliderFloat(TR("SLD_TOP_BAR_ALPHA"), &g_config.topBarAlpha, 0.0f, 0.95f, "%.2f")) {
                MarkConfigDirty();
            }
        }
        if (MonitorCheckbox(TR("CHK_TACTICAL_ALERTS"), &g_showAlertsBanner)) {
            ToastToggle("CHK_TACTICAL_ALERTS", g_showAlertsBanner);
        }
        if (MonitorCheckbox(TR("CHK_PROXIMITY_INSPECT"), &g_showProximityInspector)) {
            ToastToggle("CHK_PROXIMITY_INSPECT", g_showProximityInspector);
        }

        DrawSectionHeader(TR("SEC_MAP_CONTROLS"));
        if (MonitorCheckbox(TR("CHK_MAP_ENABLE"), &g_config.enableMinimap)) {
            MarkConfigDirty();
            ToastToggle("CHK_MAP_ENABLE", g_config.enableMinimap);
        }
        extern bool g_nearbyMode;
        if (MonitorCheckbox(TR("CHK_NEARBY_DEFAULT"), &g_nearbyMode)) {
            ToastToggle("CHK_NEARBY_DEFAULT", g_nearbyMode);
        }

        DrawSectionHeader(TR("SEC_SAVE_LOAD"));
        float saveBtnW = 200.0f * scale;
        if (rtl) {
            float avail = ImGui::GetContentRegionAvail().x;
            if (avail > saveBtnW) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - saveBtnW);
        }
        if (ImGui::Button(TR("BTN_SAVE_CONFIG"), ImVec2(saveBtnW, 32.0f * scale))) {
            SaveConfig(true);
            AddToast(TR_RAW("TOAST_MOD_TAG"), LogType::Success, "%s", TR_RAW("TOAST_CONFIG_SAVED"));
        }
    }
}
