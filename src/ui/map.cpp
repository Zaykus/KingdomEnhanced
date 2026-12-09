#include "map.h"
#include "monitor_data.h"
#include "monitor_reader.h"
#include "monitor_catalog.h"
#include "poi_locale.h"
#include "arabic_shaper.h"
#include "config.h"
#include "i18n.h"
#include "fonts.h"
#include "cheats.h"
#include "il2cpp.h"
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdio>

bool g_nearbyMode = false;
bool g_mapFull = true;

// Hold-to-teleport, filter & right-click context menu state
static int s_heldPointIdx = -1;
static DWORD s_holdStartTick = 0;
static const DWORD kTeleportHoldMs = 800; // 0.8s hold time
static int s_mapCategoryFilter = 0; // 0=All, 1=Camps, 2=Mounts, 3=Shrines/Chests, 4=Defense/Buildings, 5=Portals

static bool s_ctxMenuOpen = false;
static ImVec2 s_ctxMenuPos = ImVec2(0, 0);
static float s_ctxTargetX = 0.0f;
static std::string s_ctxTitle = "";
static MonitorPointCategory s_ctxCategory = MonitorPointCategory::Building;

void UpdateMinimapData() {
    // Polled and updated via monitor_reader.cpp
}

struct MapLabelRequest {
    int index;
    float anchor;
    float width;
    int priority;
};

struct MapLabelPlacement {
    int index;
    int row;
    float curLeft;
    float offsetFromAnchor;
    float width;
};

// 4-row layout algorithm matching original mod (O(N log N), pre-allocated per-row sorted intervals)
static std::vector<MapLabelPlacement> ArrangeMapLabels(const std::vector<MapLabelRequest>& requests, float width, int rows = 4) {
    std::vector<MapLabelPlacement> result;
    result.reserve(requests.size());
    std::vector<MapLabelRequest> sorted = requests;
    std::sort(sorted.begin(), sorted.end(), [](const MapLabelRequest& a, const MapLabelRequest& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.anchor < b.anchor;
    });

    if (rows < 1) rows = 1;
    if (rows > 8) rows = 8;
    std::vector<std::pair<float, float>> rowOccupied[8];
    for (int r = 0; r < rows; ++r) rowOccupied[r].reserve(16);

    for (const auto& req : sorted) {
        if (req.width > width) continue;
        float ideal = std::clamp(req.anchor - req.width * 0.5f, 0.0f, width - req.width);

        for (int row = 0; row < rows; row++) {
            float curLeft = ideal;
            auto& occ = rowOccupied[row];
            for (const auto& iv : occ) {
                if (curLeft + req.width + 6.0f <= iv.first) {
                    break;
                }
                if (curLeft < iv.second + 6.0f) {
                    curLeft = iv.second + 6.0f;
                }
            }

            if (curLeft + req.width <= width && std::abs(curLeft - ideal) <= 28.0f) {
                result.push_back({ req.index, row, curLeft, curLeft - req.anchor, req.width });
                auto insPos = std::lower_bound(occ.begin(), occ.end(), curLeft,
                    [](const std::pair<float, float>& iv, float val) { return iv.first < val; });
                occ.insert(insPos, { curLeft, curLeft + req.width });
                break;
            }
        }
    }
    return result;
}

static ImU32 GetCategoryColor(MonitorPointCategory cat, const std::string& name) {
    if (cat == MonitorPointCategory::Enemy) {
        return IM_COL32(242, 107, 92, 255); // Coral Red #F26B5C
    }
    if (name.find("农") != std::string::npos || name.find("Farm") != std::string::npos || name.find("농") != std::string::npos ||
        name.find("宝箱") != std::string::npos || name.find("Chest") != std::string::npos || name.find("상자") != std::string::npos ||
        name.find("보물") != std::string::npos ||
        name.find("矿") != std::string::npos || name.find("Mine") != std::string::npos || name.find("광") != std::string::npos ||
        name.find("石") != std::string::npos || name.find("Quarry") != std::string::npos || name.find("석") != std::string::npos ||
        name.find("신단") != std::string::npos) {
        return IM_COL32(125, 201, 171, 255); // Mint Green #7DC9AB
    }
    if (cat == MonitorPointCategory::Camp) {
        return IM_COL32(189, 156, 214, 255); // Lilac #BD9CD6
    }
    if (cat == MonitorPointCategory::Mount || cat == MonitorPointCategory::Special) {
        return IM_COL32(222, 186, 115, 255); // Tech Gold #DEBA73
    }
    if (cat == MonitorPointCategory::Building) {
        return IM_COL32(133, 176, 217, 255); // Defense Blue #85B0D9
    }
    return IM_COL32(166, 186, 196, 255); // Muted #A6BACC
}

void RenderMinimap(ImDrawList* dl, float screenWidth) {
    if (!g_config.enableMinimap) return;

    DWORD now = GetTickCount();
    static MonitorSnapshot s_localMinimapSnap;
    static DWORD s_lastMinimapSnapTick = 0;

    if (now - s_lastMinimapSnapTick >= 200 || !s_localMinimapSnap.playing) {
        s_localMinimapSnap = GetMonitorSnapshotCopy();
        s_lastMinimapSnapTick = now;
    }
    const auto& snap = s_localMinimapSnap;
    if (!snap.playing) return;

    extern float GetLiveMonarchX();
    float monarchX = GetLiveMonarchX();
    if (monarchX == 0.0f) monarchX = snap.player.x;

    float scale = g_config.uiScale;
    if (scale < 0.75f || scale > 2.5f) scale = 1.0f;

    ImFont* mapFont = g_config.boldFont ? (g_fontDefaultBold ? g_fontDefaultBold : g_fontDefault) : g_fontDefault;
    if (mapFont) ImGui::PushFont(mapFont);

    ImVec2 mousePos = ImGui::GetIO().MousePos;
    bool mouseDown = ImGui::IsMouseDown(0);

    // Screen margins & layout bounds (stretching across the full screen width)
    float num = 18.0f * scale;
    float width = screenWidth - 36.0f * scale;
    float topY = 12.0f * scale;
    float axisY = topY + 70.0f * scale;
    float rowH = 18.0f * scale;

    int campCount = 0;
    int portalCount = 0;
    for (const auto& pt : snap.points) {
        if (pt.category == MonitorPointCategory::Camp) campCount++;
        else if (pt.category == MonitorPointCategory::Enemy) portalCount++;
    }

    const char* titleStr = TR("MAP_TITLE");
    std::string subStr = TR_FMT("MAP_SUBTITLE_FMT", snap.vagrants, campCount, portalCount);
    const char* scopeLabel = g_nearbyMode ? TR("MAP_FULL") : TR("MAP_NEARBY");
    bool rtlMap = IsRTL();

    float titleX = rtlMap ? (num + width - ImGui::CalcTextSize(titleStr).x) : num;
    float subX   = rtlMap ? (num + width - ImGui::CalcTextSize(subStr.c_str()).x) : num;
    dl->AddText(ImVec2(titleX + 1.0f, topY + 1.0f), IM_COL32(0, 0, 0, 240), titleStr);
    dl->AddText(ImVec2(titleX, topY), IM_COL32(222, 186, 115, 255), titleStr);
    dl->AddText(ImVec2(subX + 1.0f, topY + 24.0f * scale + 1.0f), IM_COL32(0, 0, 0, 240), subStr.c_str());
    dl->AddText(ImVec2(subX, topY + 24.0f * scale), IM_COL32(166, 186, 196, 255), subStr.c_str());

    // ── 2. Category Filter Pills & Scope Button ─────────────────────────────
    ImVec2 scopeSz = ImGui::CalcTextSize(scopeLabel);
    float btnW = std::max(92.0f * scale, scopeSz.x + 20.0f * scale);
    float btnH = 26.0f * scale;
    ImVec2 btnMin = rtlMap ? ImVec2(num, topY) : ImVec2(num + width - btnW, topY);
    ImVec2 btnMax(btnMin.x + btnW, btnMin.y + btnH);
    bool btnHovered = (mousePos.x >= btnMin.x && mousePos.x <= btnMax.x && mousePos.y >= btnMin.y && mousePos.y <= btnMax.y);
    bool anyHeaderClicked = false;

    if (btnHovered && ImGui::IsMouseClicked(0)) {
        g_nearbyMode = !g_nearbyMode;
        g_mapFull = !g_nearbyMode;
        anyHeaderClicked = true;
    }

    dl->AddRectFilled(btnMin, btnMax, btnHovered ? IM_COL32(40, 55, 65, 200) : IM_COL32(24, 32, 40, 160), 4.0f * scale);
    dl->AddRect(btnMin, btnMax, IM_COL32(80, 95, 105, 180), 4.0f * scale);
    float scopeTxX = btnMin.x + (btnW - scopeSz.x) * 0.5f;
    dl->AddText(ImVec2(scopeTxX + 1.0f, btnMin.y + 4.0f * scale + 1.0f), IM_COL32(0, 0, 0, 240), scopeLabel);
    dl->AddText(ImVec2(scopeTxX, btnMin.y + 4.0f * scale), btnHovered ? IM_COL32(240, 245, 250, 255) : IM_COL32(200, 205, 215, 255), scopeLabel);

    // Category filter pills next to Scope button
    const char* filterKeys[6] = {
        "MAP_FLT_ALL", "MAP_FLT_CAMPS", "MAP_FLT_MOUNTS", "MAP_FLT_SPECIAL", "MAP_FLT_DEFENSE", "MAP_FLT_THREATS"
    };
    if (rtlMap) {
        float curPillLeft = btnMax.x + 10.0f * scale;
        float rightLimit = std::min(titleX, subX) - 16.0f * scale;
        for (int f = 5; f >= 0; f--) {
            const char* fltLabel = TR(filterKeys[f]);
            ImVec2 fSz = ImGui::CalcTextSize(fltLabel);
            float pW = fSz.x + 16.0f * scale;
            float pH = 24.0f * scale;
            ImVec2 pMin(curPillLeft, topY + 1.0f * scale);
            ImVec2 pMax(curPillLeft + pW, pMin.y + pH);
            if (pMax.x > rightLimit) break;

            bool pHover = (mousePos.x >= pMin.x && mousePos.x <= pMax.x && mousePos.y >= pMin.y && mousePos.y <= pMax.y);
            bool pActive = (s_mapCategoryFilter == f);
            if (pHover && ImGui::IsMouseClicked(0)) {
                s_mapCategoryFilter = (s_mapCategoryFilter == f) ? 0 : f;
                anyHeaderClicked = true;
            }

            ImU32 bgCol = pActive ? IM_COL32(62, 50, 26, 220) : (pHover ? IM_COL32(36, 48, 58, 190) : IM_COL32(20, 26, 34, 145));
            ImU32 bdCol = pActive ? IM_COL32(222, 186, 115, 230) : IM_COL32(70, 85, 95, 150);
            ImU32 txCol = pActive ? IM_COL32(245, 215, 130, 255) : (pHover ? IM_COL32(235, 240, 245, 255) : IM_COL32(170, 182, 192, 235));

            dl->AddRectFilled(pMin, pMax, bgCol, 3.5f * scale);
            dl->AddRect(pMin, pMax, bdCol, 3.5f * scale);
            dl->AddText(ImVec2(pMin.x + 8.0f * scale + 1.0f, pMin.y + 3.0f * scale + 1.0f), IM_COL32(0, 0, 0, 240), fltLabel);
            dl->AddText(ImVec2(pMin.x + 8.0f * scale, pMin.y + 3.0f * scale), txCol, fltLabel);

            curPillLeft = pMax.x + 6.0f * scale;
        }
    } else {
        float curPillRight = btnMin.x - 10.0f * scale;
        for (int f = 5; f >= 0; f--) {
            const char* fltLabel = TR(filterKeys[f]);
            ImVec2 fSz = ImGui::CalcTextSize(fltLabel);
            float pW = fSz.x + 16.0f * scale;
            float pH = 24.0f * scale;
            ImVec2 pMin(curPillRight - pW, topY + 1.0f * scale);
            ImVec2 pMax(curPillRight, pMin.y + pH);
            if (pMin.x < num + 260.0f * scale) break; // Respect title area on narrow screens

            bool pHover = (mousePos.x >= pMin.x && mousePos.x <= pMax.x && mousePos.y >= pMin.y && mousePos.y <= pMax.y);
            bool pActive = (s_mapCategoryFilter == f);
            if (pHover && ImGui::IsMouseClicked(0)) {
                s_mapCategoryFilter = (s_mapCategoryFilter == f) ? 0 : f;
                anyHeaderClicked = true;
            }

            ImU32 bgCol = pActive ? IM_COL32(62, 50, 26, 220) : (pHover ? IM_COL32(36, 48, 58, 190) : IM_COL32(20, 26, 34, 145));
            ImU32 bdCol = pActive ? IM_COL32(222, 186, 115, 230) : IM_COL32(70, 85, 95, 150);
            ImU32 txCol = pActive ? IM_COL32(245, 215, 130, 255) : (pHover ? IM_COL32(235, 240, 245, 255) : IM_COL32(170, 182, 192, 235));

            dl->AddRectFilled(pMin, pMax, bgCol, 3.5f * scale);
            dl->AddRect(pMin, pMax, bdCol, 3.5f * scale);
            dl->AddText(ImVec2(pMin.x + 8.0f * scale + 1.0f, pMin.y + 3.0f * scale + 1.0f), IM_COL32(0, 0, 0, 240), fltLabel);
            dl->AddText(ImVec2(pMin.x + 8.0f * scale, pMin.y + 3.0f * scale), txCol, fltLabel);

            curPillRight = pMin.x - 6.0f * scale;
        }
    }

    // ── 3. Coordinate Viewport Range ────────────────────────────────────────
    // Center the panoramic timeline symmetrically on the Castle (or Campfire) so the Castle is always at exactly 50% (dead center)
    float castleX = 0.0f;
    bool foundCastle = false;

    // 1. Use main-thread snapshot Castle position (avoids cross-thread IL2CPP/Unity calls on render thread)
    if (snap.hasCastleX) {
        castleX = snap.castleX;
        foundCastle = true;
    }

    // 2. Fallback to scanned POIs
    if (!foundCastle) {
        for (const auto& pt : snap.points) {
            if (pt.key == "castle" || pt.name.find("Castle") != std::string::npos ||
                pt.name.find("城堡") != std::string::npos || pt.name.find("성") != std::string::npos ||
                pt.key == "campfire" || pt.name.find("Campfire") != std::string::npos ||
                pt.name.find("Town Center") != std::string::npos) {
                castleX = pt.x;
                foundCastle = true;
                break;
            }
        }
    }

    // 3. Absolute fallback to middle of island bounds
    if (!foundCastle) {
        castleX = (snap.leftBound + snap.rightBound) * 0.5f;
    }

    float halfW = width * 0.5f;
    float centerX = num + halfW;

    static const void* s_lastBoundsPtsPtr = nullptr;
    static size_t s_lastBoundsPtsCount = 0;
    static float s_lastSnapLeft = 0.0f, s_lastSnapRight = 0.0f;
    static float s_cachedMinWorldX = 0.0f, s_cachedMaxWorldX = 0.0f;
    if (snap.points.ptr.get() != s_lastBoundsPtsPtr || snap.points.size() != s_lastBoundsPtsCount ||
        snap.leftBound != s_lastSnapLeft || snap.rightBound != s_lastSnapRight) {
        s_lastBoundsPtsPtr = snap.points.ptr.get();
        s_lastBoundsPtsCount = snap.points.size();
        s_lastSnapLeft = snap.leftBound;
        s_lastSnapRight = snap.rightBound;
        float mn = snap.leftBound;
        float mx = snap.rightBound;
        for (const auto& pt : snap.points) {
            if (pt.x < mn) mn = pt.x;
            if (pt.x > mx) mx = pt.x;
        }
        s_cachedMinWorldX = mn;
        s_cachedMaxWorldX = mx;
    }
    float minWorldX = s_cachedMinWorldX;
    float maxWorldX = s_cachedMaxWorldX;
    float leftDist = std::max(60.0f, std::abs(castleX - minWorldX) + 12.0f);
    float rightDist = std::max(60.0f, std::abs(maxWorldX - castleX) + 12.0f);
    float wing = std::max(leftDist, rightDist);
    float leftWing = wing;
    float rightWing = wing;

    float left = snap.leftBound;
    float right = snap.rightBound;
    if (g_nearbyMode) {
        if (right - left > 140.0f) {
            left = std::max(snap.leftBound, std::min(monarchX - 70.0f, snap.rightBound - 140.0f));
            right = std::min(snap.rightBound, left + 140.0f);
        }
    }
    float length = std::max(10.0f, right - left);

    auto WorldToScreenX = [&](float worldX) -> float {
        if (g_nearbyMode) {
            return num + ((worldX - left) / length) * width;
        }
        float norm = (worldX - castleX) / wing;
        norm = std::clamp(norm, -1.0f, 1.0f);
        return centerX + norm * halfW;
    };

    auto ScreenToWorldX = [&](float scrX) -> float {
        if (g_nearbyMode) {
            return left + ((scrX - num) / width) * length;
        }
        float norm = (scrX - centerX) / halfW;
        norm = std::clamp(norm, -1.0f, 1.0f);
        return castleX + norm * wing;
    };

    // ── 4. Main Timeline Axis Line ──────────────────────────────────────────
    dl->AddLine(ImVec2(num, axisY), ImVec2(num + width, axisY), IM_COL32(60, 75, 82, 230), 2.0f * scale);

    // Outer wall fortified territory highlight
    if (snap.wallAlert.leftX != 0.0f && snap.wallAlert.rightX != 0.0f) {
        float fLeft = std::clamp(WorldToScreenX(snap.wallAlert.leftX), num, num + width);
        float fRight = std::clamp(WorldToScreenX(snap.wallAlert.rightX), num, num + width);
        if (fRight > fLeft) {
            dl->AddLine(ImVec2(fLeft, axisY), ImVec2(fRight, axisY), IM_COL32(90, 140, 190, 140), 3.0f * scale);
        }
    }

    // ── 5. Point Clustering & Deduplication with Layout Caching ───────────
    struct ClusteredPoint {
        std::string name;
        std::string key;
        float x;
        MonitorPointCategory category;
        int count;
        int campPeople;
        int price;
    };

    static std::vector<ClusteredPoint> s_cachedClusters;
    static std::vector<std::string> s_cachedRawLabels;
    static std::vector<std::string> s_cachedLabelStrings;
    static std::vector<MapLabelPlacement> s_cachedPlacements;
    static float s_lastLeft = -9999.0f, s_lastRight = -9999.0f, s_lastWidth = 0.0f;
    static float s_lastLayoutMonarchX = -9999.0f;
    static size_t s_lastPointsCount = 0;
    static const void* s_lastPointsPtr = nullptr;
    static int s_lastFilter = -1;
    static Lang s_lastLang = Lang::English;
    static DWORD s_lastLayoutTime = 0;

    bool needsRelayout = (std::abs(width - s_lastWidth) > 2.0f ||
                          snap.points.size() != s_lastPointsCount ||
                          snap.points.ptr.get() != s_lastPointsPtr ||
                          s_mapCategoryFilter != s_lastFilter ||
                          GetLanguage() != s_lastLang ||
                          (g_nearbyMode && (std::abs(monarchX - s_lastLayoutMonarchX) > 35.0f && (now - s_lastLayoutTime > 1200))) ||
                          (!g_nearbyMode && (std::abs(leftWing - s_lastLeft) > 10.0f || std::abs(rightWing - s_lastRight) > 10.0f)));

    if (needsRelayout) {
        s_lastLeft = leftWing;
        s_lastRight = rightWing;
        s_lastWidth = width;
        s_lastLayoutMonarchX = monarchX;
        s_lastPointsCount = snap.points.size();
        s_lastPointsPtr = snap.points.ptr.get();
        s_lastFilter = s_mapCategoryFilter;
        s_lastLang = GetLanguage();
        s_lastLayoutTime = now;

        s_cachedClusters.clear();
        float unitsPerCell = (g_nearbyMode ? length : (leftWing + rightWing)) * 24.0f / width;

        for (const auto& pt : snap.points) {
            if (g_nearbyMode && (pt.x < left || pt.x > right)) continue;

            // Apply category filter pill if active
            if (s_mapCategoryFilter == 1 && pt.category != MonitorPointCategory::Camp) continue;
            if (s_mapCategoryFilter == 2 && pt.category != MonitorPointCategory::Mount) continue;
            if (s_mapCategoryFilter == 3 && pt.category != MonitorPointCategory::Special) continue;
            if (s_mapCategoryFilter == 4 && pt.category != MonitorPointCategory::Building) continue;
            if (s_mapCategoryFilter == 5 && pt.category != MonitorPointCategory::Enemy) continue;

            std::string displayName = (GetLanguage() == Lang::Chinese && !pt.nameZh.empty()) ? pt.nameZh :
                                      (GetLanguage() == Lang::Korean && !pt.nameKo.empty()) ? pt.nameKo :
                                      (GetLanguage() == Lang::Arabic) ? FormatLocalizedPOIName(pt.name, false) : pt.name;

            int cell = (int)std::floor((pt.x - left) / std::max(1.0f, unitsPerCell));
            bool merged = false;
            for (auto& cl : s_cachedClusters) {
                // Deduplicate Castle vs Campfire
                if (pt.key == "campfire" && cl.key == "castle" && std::abs(cl.x - pt.x) <= 3.0f) {
                    merged = true;
                    break;
                }
                if (pt.key == "castle" && cl.key == "campfire" && std::abs(cl.x - pt.x) <= 3.0f) {
                    cl.name = displayName;
                    cl.key = "castle";
                    cl.category = pt.category;
                    cl.x = pt.x;
                    merged = true;
                    break;
                }
                int clCell = (int)std::floor((cl.x - left) / std::max(1.0f, unitsPerCell));
                if ((cl.name == displayName && clCell == cell) || (cl.key == pt.key && cl.name == displayName && std::abs(cl.x - pt.x) <= 2.0f)) {
                    cl.count++;
                    if (pt.campPeople >= 0) {
                        if (cl.campPeople < 0) cl.campPeople = pt.campPeople;
                        else cl.campPeople += pt.campPeople;
                    }
                    merged = true;
                    break;
                }
            }
            if (!merged) {
                s_cachedClusters.push_back({ displayName, pt.key, pt.x, pt.category, 1, pt.campPeople, pt.upgradeCost });
            }
        }

        // Prepare label requests
        std::vector<MapLabelRequest> requests;
        s_cachedRawLabels.clear();
        s_cachedLabelStrings.clear();
        requests.reserve(s_cachedClusters.size());
        s_cachedRawLabels.reserve(s_cachedClusters.size());
        s_cachedLabelStrings.reserve(s_cachedClusters.size());

        for (size_t i = 0; i < s_cachedClusters.size(); i++) {
            const auto& cl = s_cachedClusters[i];
            std::string fullLabel = cl.name;
            if (cl.key == "castle" || fullLabel == "Town Center / Castle" || fullLabel == "Castle" ||
                fullLabel == "城堡" || fullLabel == "마을 회관 / 성" || fullLabel == "성") {
                fullLabel = TR_RAW("CAT_CASTLE");
            }
            if (cl.count > 1) {
                fullLabel += " ×" + std::to_string(cl.count);
            }
            if (cl.category == MonitorPointCategory::Camp && cl.campPeople >= 0) {
                if (GetLanguage() == Lang::Chinese) {
                    fullLabel += " · " + std::to_string(cl.campPeople) + "人";
                } else if (GetLanguage() == Lang::Korean) {
                    fullLabel += " · " + std::to_string(cl.campPeople) + "명";
                } else {
                    fullLabel += " (" + std::to_string(cl.campPeople) + ")";
                }
            } else if (cl.category == MonitorPointCategory::Special && cl.campPeople > 0) {
                // Gem chest gem count
                fullLabel += " (" + std::to_string(cl.campPeople) + ")";
            }

            s_cachedRawLabels.push_back(fullLabel);
            std::string shapedLabel = rtlMap ? ShapeDynamic(fullLabel) : fullLabel;
            s_cachedLabelStrings.push_back(shapedLabel);

            ImVec2 tsz = ImGui::CalcTextSize(shapedLabel.c_str());
            float reqW = tsz.x + 6.0f * scale;
            float anchorX = WorldToScreenX(cl.x) - num;
            int priority = 0;
            if (cl.key == "castle" || cl.key == "cave") priority = 120;
            else if (cl.category == MonitorPointCategory::Camp || cl.category == MonitorPointCategory::Mount) priority = 100;
            else if (cl.category == MonitorPointCategory::Enemy) priority = 90;
            else if (cl.category == MonitorPointCategory::Special) priority = 80;

            requests.push_back({ (int)i, anchorX, reqW, priority });
        }

        s_cachedPlacements = ArrangeMapLabels(requests, width, 4);
    }

    const auto& clusters = s_cachedClusters;
    const auto& labelStrings = s_cachedLabelStrings;
    const auto& placements = s_cachedPlacements;

    // ── 6. Render Placed Labels, Pins & Tick Marks ──────────────────────────
    std::string hoveredSummary = "";
    bool anyLabelHovered = false;

    for (const auto& plc : placements) {
        const auto& cl = clusters[plc.index];
        const std::string& text = labelStrings[plc.index];
        ImU32 catColor = GetCategoryColor(cl.category, cl.name);

        float anchorX = std::round(WorldToScreenX(cl.x));
        float labelX = std::clamp(std::round(anchorX + plc.offsetFromAnchor), num, num + width - plc.width);

        // 4-row Y position
        float labelY = 0.0f;
        if (plc.row == 2) {
            labelY = axisY - rowH * 2.0f - 10.0f * scale; // Row 2 (upper tier 2)
        } else if (plc.row == 0) {
            labelY = axisY - rowH - 10.0f * scale;        // Row 0 (upper tier 1)
        } else if (plc.row == 1) {
            labelY = axisY + 13.0f * scale;              // Row 1 (lower tier 1)
        } else {
            labelY = axisY + rowH + 13.0f * scale;       // Row 3 (lower tier 2)
        }

        float pinY = (plc.row % 2 == 0) ? (labelY + rowH - 4.0f * scale) : (labelY - 2.0f * scale);
        float labelClampedX = std::clamp(anchorX, labelX + 2.0f, labelX + plc.width - 2.0f);

        // Vertical pin line connecting to axis
        dl->AddLine(ImVec2(anchorX, std::min(pinY, axisY)), ImVec2(anchorX, std::max(pinY, axisY)), IM_COL32(60, 75, 82, 220), 1.5f * scale);
        // Horizontal elbow if label shifted
        dl->AddLine(ImVec2(std::min(anchorX, labelClampedX), pinY), ImVec2(std::max(anchorX, labelClampedX), pinY), IM_COL32(60, 75, 82, 220), 1.0f * scale);

        // Tick mark on timeline
        dl->AddRectFilled(ImVec2(anchorX - 2.0f * scale, axisY - 4.0f * scale), ImVec2(anchorX + 2.0f * scale, axisY + 5.0f * scale), catColor);

        // Text label with 1px black drop shadow
        dl->AddText(ImVec2(labelX + 1.0f, labelY + 1.0f), IM_COL32(0, 0, 0, 240), text.c_str());
        dl->AddText(ImVec2(labelX, labelY), catColor, text.c_str());

        // Check hover
        bool isHovered = (mousePos.x >= labelX && mousePos.x <= labelX + plc.width &&
                          mousePos.y >= labelY && mousePos.y <= labelY + rowH) ||
                         (mousePos.x >= anchorX - 5.0f && mousePos.x <= anchorX + 5.0f &&
                          mousePos.y >= axisY - 6.0f && mousePos.y <= axisY + 8.0f);

        if (isHovered) {
            anyLabelHovered = true;
            dl->AddLine(ImVec2(labelX, labelY + rowH - 2.0f * scale), ImVec2(labelX + plc.width, labelY + rowH - 2.0f * scale), IM_COL32(222, 186, 115, 255), 1.5f * scale);

            float dist = std::abs(cl.x - monarchX);
            const char* dirKey = (cl.x < monarchX) ? "MAP_DIR_WEST" : "MAP_DIR_EAST";
            const char* dirRaw = TR_RAW(dirKey);
            const std::string& rawText = (plc.index >= 0 && plc.index < (int)s_cachedRawLabels.size()) ? s_cachedRawLabels[plc.index] : text;
            char hoverBuf[512];
            if (GetLanguage() == Lang::Chinese || GetLanguage() == Lang::Korean) {
                snprintf(hoverBuf, sizeof(hoverBuf), TR_RAW("MAP_HOVER_FMT"), rawText.c_str(), cl.x, dirRaw, dist);
            } else {
                snprintf(hoverBuf, sizeof(hoverBuf), TR_RAW("MAP_HOVER_FMT"), rawText.c_str(), cl.x, dist, dirRaw);
            }
            std::string rawSummary = std::string(hoverBuf) + "  " + TR_RAW("MAP_CTX_HINT");
            hoveredSummary = rtlMap ? ShapeDynamic(rawSummary) : rawSummary;

            // Right-click opens tactical POI context menu
            if (ImGui::IsMouseClicked(1)) {
                s_ctxMenuOpen = true;
                s_ctxMenuPos = mousePos;
                s_ctxTargetX = cl.x;
                s_ctxTitle = text;
                s_ctxCategory = cl.category;
                s_heldPointIdx = -1;
            }
            // Instant double-click teleport on any label
            else if (ImGui::IsMouseDoubleClicked(0)) {
                TeleportMonarchTo(cl.x);
                s_heldPointIdx = -1;
            } else if (mouseDown && !s_ctxMenuOpen) {
                if (s_heldPointIdx != plc.index) {
                    s_heldPointIdx = plc.index;
                    s_holdStartTick = now;
                }
                const float kPi = 3.14159265f;
                float holdProgress = std::clamp((float)(now - s_holdStartTick) / (float)kTeleportHoldMs, 0.0f, 1.0f);
                dl->PathArcTo(ImVec2(anchorX, axisY), 12.0f * scale, -kPi * 0.5f, -kPi * 0.5f + holdProgress * kPi * 2.0f, 32);
                dl->PathStroke(IM_COL32(222, 186, 115, 255), 0, 3.0f * scale);

                float remainSec = std::max(0.0f, 0.8f - (float)(now - s_holdStartTick) * 0.001f);
                hoveredSummary = TR_FMT("MAP_TPORT_FMT", remainSec);

                if (now - s_holdStartTick >= kTeleportHoldMs) {
                    TeleportMonarchTo(cl.x);
                    s_heldPointIdx = -1;
                }
            }
        }
    }

    // Direct Timeline Axis Hover & Double-Click Teleport anywhere along the island timeline!
    if (!anyLabelHovered && !anyHeaderClicked &&
        mousePos.x >= num && mousePos.x <= num + width &&
        mousePos.y >= axisY - 12.0f * scale && mousePos.y <= axisY + 12.0f * scale) {
        float targetX = ScreenToWorldX(mousePos.x);
        float dist = std::abs(targetX - monarchX);
        const char* dirRaw = TR_RAW((targetX < monarchX) ? "MAP_DIR_WEST" : "MAP_DIR_EAST");

        // Subtle vertical crosshair cursor on axis
        dl->AddLine(ImVec2(mousePos.x, axisY - 7.0f * scale), ImVec2(mousePos.x, axisY + 7.0f * scale), IM_COL32(222, 186, 115, 200), 1.5f * scale);

        if (GetLanguage() == Lang::Chinese || GetLanguage() == Lang::Korean) {
            hoveredSummary = TR_FMT("MAP_AXIS_FMT", targetX, dirRaw, dist);
        } else {
            hoveredSummary = TR_FMT("MAP_AXIS_FMT", targetX, dist, dirRaw);
        }

        if (ImGui::IsMouseDoubleClicked(0)) {
            TeleportMonarchTo(targetX);
        }
    }

    if (!mouseDown) {
        s_heldPointIdx = -1;
    }

    // ── 7. Monarch Crown Indicator on Timeline ──────────────────────────────
    float playerScreenX = std::round(WorldToScreenX(monarchX));
    if (playerScreenX >= num && playerScreenX <= num + width) {
        ImU32 gold = IM_COL32(222, 186, 115, 255);
        // Base rect
        dl->AddRectFilled(ImVec2(playerScreenX - 5.0f * scale, axisY - 9.0f * scale), ImVec2(playerScreenX + 5.0f * scale, axisY + 4.0f * scale), gold);
        // Crown rim / peaks
        dl->AddRectFilled(ImVec2(playerScreenX - 8.0f * scale, axisY - 13.0f * scale), ImVec2(playerScreenX + 8.0f * scale, axisY - 9.0f * scale), gold);
        // Cutouts
        dl->AddRectFilled(ImVec2(playerScreenX - 4.0f * scale, axisY - 13.0f * scale), ImVec2(playerScreenX - 2.0f * scale, axisY - 10.0f * scale), IM_COL32(10, 15, 20, 255));
        dl->AddRectFilled(ImVec2(playerScreenX + 2.0f * scale, axisY - 13.0f * scale), ImVec2(playerScreenX + 4.0f * scale, axisY - 10.0f * scale), IM_COL32(10, 15, 20, 255));
    }

    // ── 8. Greed Enemy Icon & Count (Below Timeline) ────────────────────────
    for (const auto& ec : snap.enemyClusters) {
        if (g_nearbyMode && (ec.x < left || ec.x > right)) continue;
        float ex = std::round(WorldToScreenX(ec.x));
        float ey = axisY + rowH * 2.0f + 26.0f * scale;
        ImU32 coralRed = IM_COL32(242, 107, 92, 255);

        // Head body
        dl->AddRectFilled(ImVec2(ex - 7.0f * scale, ey + 4.0f * scale), ImVec2(ex + 7.0f * scale, ey + 18.0f * scale), coralRed);
        // Left horn
        dl->AddRectFilled(ImVec2(ex - 9.0f * scale, ey), ImVec2(ex - 5.0f * scale, ey + 8.0f * scale), coralRed);
        // Right horn
        dl->AddRectFilled(ImVec2(ex + 5.0f * scale, ey), ImVec2(ex + 9.0f * scale, ey + 8.0f * scale), coralRed);
        // Eyes
        dl->AddRectFilled(ImVec2(ex - 4.0f * scale, ey + 8.0f * scale), ImVec2(ex - 2.0f * scale, ey + 11.0f * scale), IM_COL32(12, 17, 22, 255));
        dl->AddRectFilled(ImVec2(ex + 2.0f * scale, ey + 8.0f * scale), ImVec2(ex + 4.0f * scale, ey + 11.0f * scale), IM_COL32(12, 17, 22, 255));

        // Enemy count text below
        char cntBuf[16];
        snprintf(cntBuf, sizeof(cntBuf), "%d", ec.totalCount);
        dl->AddText(ImVec2(ex - 4.0f * scale + 1.0f, ey + 20.0f * scale + 1.0f), IM_COL32(0, 0, 0, 240), cntBuf);
        dl->AddText(ImVec2(ex - 4.0f * scale, ey + 20.0f * scale), IM_COL32(230, 235, 240, 255), cntBuf);
    }

    // ── 9. Footnotes Below Timeline ─────────────────────────────────────────
    int unplacedCount = (int)clusters.size() - (int)placements.size();
    float footY = axisY + rowH * 2.0f + 18.0f * scale;

    if (!hoveredSummary.empty()) {
        float footX = rtlMap ? (num + width - ImGui::CalcTextSize(hoveredSummary.c_str()).x) : num;
        dl->AddText(ImVec2(footX + 1.0f, footY + 1.0f), IM_COL32(0, 0, 0, 240), hoveredSummary.c_str());
        dl->AddText(ImVec2(footX, footY), IM_COL32(222, 186, 115, 255), hoveredSummary.c_str());
    } else if (unplacedCount > 0) {
        std::string crowdedStr = TR_FMT("MAP_CROWDED_FMT", unplacedCount);
        float footX = rtlMap ? (num + width - ImGui::CalcTextSize(crowdedStr.c_str()).x) : num;
        dl->AddText(ImVec2(footX + 1.0f, footY + 1.0f), IM_COL32(0, 0, 0, 240), crowdedStr.c_str());
        dl->AddText(ImVec2(footX, footY), IM_COL32(166, 186, 196, 255), crowdedStr.c_str());
    }

    // ── 10. Right-Click Tactical POI Context Menu ───────────────────────────
    if (s_ctxMenuOpen) {
        struct CtxItem {
            const char* label;
            int actionId; // 0=Teleport, 1=Recruit Vagrants, 2=Destroy Portals, 3=Repair Walls, 4=Summon Mount, 5=Squad Assault
        };
        std::vector<CtxItem> ctxItems;
        ctxItems.push_back({ TR("MAP_CTX_TELEPORT"), 0 });
        if (s_ctxCategory == MonitorPointCategory::Camp) {
            ctxItems.push_back({ TR("BTN_RECRUIT_VAGRANTS"), 1 });
        } else if (s_ctxCategory == MonitorPointCategory::Mount) {
            ctxItems.push_back({ TR("MAP_CTX_SUMMON_MOUNT"), 4 });
        } else if (s_ctxCategory == MonitorPointCategory::Enemy) {
            ctxItems.push_back({ TR("MAP_CTX_SQUAD_ASSAULT"), 5 });
            ctxItems.push_back({ TR("BTN_SQUAD_RESET"), 6 });
            ctxItems.push_back({ TR("BTN_DESTROY_PORTALS"), 2 });
        } else if (s_ctxCategory == MonitorPointCategory::Building) {
            ctxItems.push_back({ TR("BTN_REPAIR_WALLS"), 3 });
        }

        float padX = 10.0f * scale;
        float padY = 6.0f * scale;
        float itemH = 24.0f * scale;
        float menuW = ImGui::CalcTextSize(s_ctxTitle.c_str()).x + padX * 2.0f;
        for (const auto& item : ctxItems) {
            float iw = ImGui::CalcTextSize(item.label).x + padX * 2.0f + 12.0f * scale;
            if (iw > menuW) menuW = iw;
        }
        menuW = std::max(menuW, 150.0f * scale);
        float headerH = 24.0f * scale;
        float menuH = headerH + (float)ctxItems.size() * itemH + padY;

        ImGuiIO& io = ImGui::GetIO();
        float mx = std::clamp(s_ctxMenuPos.x, 12.0f, io.DisplaySize.x - menuW - 12.0f);
        float my = std::clamp(s_ctxMenuPos.y + 4.0f, 12.0f, io.DisplaySize.y - menuH - 12.0f);

        ImDrawList* fgDl = ImGui::GetForegroundDrawList();
        fgDl->AddRectFilled(ImVec2(mx + 2.0f, my + 3.0f), ImVec2(mx + menuW + 2.0f, my + menuH + 3.0f), IM_COL32(0, 0, 0, 140), 6.0f * scale);
        fgDl->AddRectFilled(ImVec2(mx, my), ImVec2(mx + menuW, my + menuH), IM_COL32(16, 22, 28, 248), 6.0f * scale);
        fgDl->AddRect(ImVec2(mx, my), ImVec2(mx + menuW, my + menuH), IM_COL32(222, 186, 115, 220), 6.0f * scale, 0, 1.5f * scale);

        // Header title
        float ctxTitleX = rtlMap ? (mx + menuW - padX - ImGui::CalcTextSize(s_ctxTitle.c_str()).x) : (mx + padX);
        fgDl->AddText(ImVec2(ctxTitleX, my + 4.0f * scale), IM_COL32(222, 186, 115, 255), s_ctxTitle.c_str());
        fgDl->AddLine(ImVec2(mx + 6.0f * scale, my + headerH - 2.0f * scale), ImVec2(mx + menuW - 6.0f * scale, my + headerH - 2.0f * scale), IM_COL32(222, 186, 115, 90), 1.0f);

        bool clickedInside = false;
        for (size_t i = 0; i < ctxItems.size(); i++) {
            float iy = my + headerH + (float)i * itemH;
            bool itemHovered = (mousePos.x >= mx + 4.0f * scale && mousePos.x <= mx + menuW - 4.0f * scale &&
                                mousePos.y >= iy && mousePos.y <= iy + itemH);
            if (itemHovered) {
                fgDl->AddRectFilled(ImVec2(mx + 4.0f * scale, iy), ImVec2(mx + menuW - 4.0f * scale, iy + itemH - 1.0f), IM_COL32(55, 45, 28, 220), 4.0f * scale);
                if (ImGui::IsMouseClicked(0)) {
                    clickedInside = true;
                    int act = ctxItems[i].actionId;
                    if (act == 0) TeleportMonarchTo(s_ctxTargetX);
                    else if (act == 1) RecruitAllVagrants();
                    else if (act == 2) DestroyAllPortals();
                    else if (act == 3) RepairAllWalls();
                    else if (act == 4) SummonMountNearX(s_ctxTargetX);
                    else if (act == 5) LaunchSquadAssaultAtX(s_ctxTargetX, castleX);
                    else if (act == 6) ResetKnightSquadRally();
                    s_ctxMenuOpen = false;
                }
            }
            float itemX = rtlMap ? (mx + menuW - padX - ImGui::CalcTextSize(ctxItems[i].label).x) : (mx + padX);
            fgDl->AddText(ImVec2(itemX, iy + 3.0f * scale), itemHovered ? IM_COL32(255, 225, 130, 255) : IM_COL32(225, 232, 238, 255), ctxItems[i].label);
        }

        // Dismiss context menu if user clicks outside or presses Escape
        if (!clickedInside && (ImGui::IsMouseClicked(0) || ImGui::IsKeyPressed(ImGuiKey_Escape))) {
            bool insideBox = (mousePos.x >= mx && mousePos.x <= mx + menuW && mousePos.y >= my && mousePos.y <= my + menuH);
            if (!insideBox || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                s_ctxMenuOpen = false;
            }
        }
    }

    if (mapFont) ImGui::PopFont();
}
