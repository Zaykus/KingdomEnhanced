#pragma once
#include <windows.h>
#include "imgui.h"

void RenderMinimap(ImDrawList* dl, float screenWidth);
void UpdateMinimapData();
extern bool g_nearbyMode;
extern bool g_mapFull;
