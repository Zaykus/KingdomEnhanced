#pragma once
#include <vector>

void InitLabFeatures();
void SetSeason(int season); // 0=Spring, 1=Summer, 2=Autumn, 3=Winter
void SetWeather(int weatherType); // 1=Clear, 2=Rain, 3=Storm, 4=Fog
void DoLabWeatherTick();
void SkipTimePhase();
void SetBloodMoon(bool disabled);
void ApplyDayTimeScale(float scale);
void ApplyIndestructibleWalls();
void InstantCastleUpgrade();
void UpdateBallistaBoost();
void UpdateCatapultBoost();
void UpdateEliteKnights();
void UpdateLabUnitAndWorldBuffs();
void StockCatapultBarrels(int count);
void GetActiveSiegeWeapons(std::vector<void*>& outWeapons);
void UpdateCampSpawnRate();
void ResetLabTransitionCaches();
void DoLabDayTick();
void DoLabSeasonTick();

bool IsStoneTechUnlocked();
bool IsIronTechUnlocked();
void SetStoneTechUnlocked(bool unlock);
void SetIronTechUnlocked(bool unlock);
