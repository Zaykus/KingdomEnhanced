#pragma once
#include <string>
#include <vector>

struct MusicTrackInfo {
    int index = -1;
    std::string rawName;
    std::string displayName;
    std::string category;
    float durationSec = 0.0f;
    bool isFavorite = false;
};

struct MusicSnapshot {
    bool ready = false;
    bool isPlaying = false;
    bool isPaused = false;
    bool directorBlocked = false;
    bool sfxMuted = false;
    int currentIndex = -1;
    std::string currentTrackName;
    float currentTime = 0.0f;
    float totalLength = 0.0f;
    float pitch = 1.0f;
    float musicVolume = 0.5f;
    float sfxVolume = 1.0f;
    std::vector<MusicTrackInfo> tracks;
};

void UpdateMusicPlayer();
MusicSnapshot GetMusicSnapshot();

void MusicPlayIndex(int index);
void MusicTogglePause();
void MusicStop();
void MusicNext();
void MusicPrev();
void MusicSeek(float seconds);
void MusicSetPitch(float pitch);
void MusicSetRepeatMode(int mode);
void MusicSetBlockDirector(bool block);
void MusicSetVolumes(float musicVol, float sfxVol);
void MusicSetOnlyMode(bool muteSfx);
void MusicToggleFavorite(const std::string& rawName);
void MusicRefreshLibrary();
void ResetMusicPlayerOnMenu();
void SyncMusicSettingsOnMainThread();
