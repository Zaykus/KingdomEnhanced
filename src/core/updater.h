#pragma once
#include <string>

#define MOD_VERSION_MAJOR 0
#define MOD_VERSION_MINOR 7
#define MOD_VERSION_PATCH 2
#define MOD_VERSION_STR   "0.7.2-alpha"
#define MOD_RELEASES_URL  "https://github.com/Zaykus/KingdomEnhanced/releases"
#include "build_config.h"

enum class UpdateState {
    Idle = 0,
    Checking,
    UpToDate,
    UpdateAvailable,
    Downloading,
    Installing,
    InstalledPendingRestart,
    Error
};

struct UpdateInfo {
    UpdateState state = UpdateState::Idle;
    std::string currentVersion = KE_VERSION_LABEL;
    std::string latestTag;
    std::string releaseUrl = MOD_RELEASES_URL;
    std::string downloadUrl;
    std::string errorDetail;
    bool assetIsZip = false;
    int downloadPercent = 0;
};

void CleanupOldUpdateBinary();
void InitUpdater();
void CheckForUpdatesAsync(bool isStartup = false);
void DownloadAndInstallUpdateAsync();
void OpenReleasesPageInBrowser();
UpdateInfo GetUpdateInfoCopy();
