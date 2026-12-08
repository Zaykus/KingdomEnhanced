#pragma once
#include "build_config.h"

static constexpr int TAB_IDX_PLAYER   = 0;
static constexpr int TAB_IDX_ECONOMY  = 1;
static constexpr int TAB_IDX_ARMY     = 2;
static constexpr int TAB_IDX_KINGDOM  = 3;
static constexpr int TAB_IDX_SPAWNER  = 4;
static constexpr int TAB_IDX_HARD     = 5;
static constexpr int TAB_IDX_MONITOR  = 6;
#if KE_ENABLE_MUSIC_HUB
static constexpr int TAB_IDX_MUSIC    = 7;
static constexpr int TAB_IDX_SETTINGS = 8;
static constexpr int TAB_IDX_LOGS     = 9;
static constexpr int TAB_COUNT        = 10;
#else
static constexpr int TAB_IDX_SETTINGS = 7;
static constexpr int TAB_IDX_LOGS     = 8;
static constexpr int TAB_COUNT        = 9;
#endif

void RenderModMenu();
int GetActiveTab();
void SetActiveTab(int tab);

