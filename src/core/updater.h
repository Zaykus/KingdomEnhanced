#pragma once
#include <string>

#define MOD_VERSION_MAJOR 0
#define MOD_VERSION_MINOR 7
#define MOD_VERSION_PATCH 3
#define MOD_VERSION_STR   "0.7.5-alpha"
#define MOD_RELEASES_URL  "https://github.com/Zaykus/KingdomEnhanced/releases"
#include "build_config.h"

enum class UpdateState {
    Idle = 0,
    Checking,
    UpToDate,
    UpdateAvailable,
    Error
};

struct UpdateInfo {
    UpdateState state = UpdateState::Idle;
    std::string currentVersion = KE_VERSION_LABEL;
    std::string latestTag;
    std::string releaseUrl = MOD_RELEASES_URL;
    std::string errorDetail;
};

void InitUpdater();
void CheckForUpdatesAsync(bool isStartup = false);
void OpenReleasesPageInBrowser();
UpdateInfo GetUpdateInfoCopy();
