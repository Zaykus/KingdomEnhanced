#pragma once

bool SpawnUnit(const char* tag, int amount = 1, bool atCampfire = true);
bool SpawnHermit(const char* hermitName);
bool IsUnitAvailable(const char* tag);
bool IsHermitAvailable(const char* hermitName);
void UpdateSpawnerAvailability();
void ResetSpawnerCaches();
bool SpawnEnemy(const char* enemyName, int amount = 1);
bool SpawnEnemyType(int enemyType, int amount = 1);
bool SpawnAnimal(const char* animalType, int amount = 1);
bool SpawnMount(const char* mountName);
bool IsMountAlreadySpawned(const char* mountName);
void DeduplicateAndScanMounts();
void ClearCoins();
void SpawnPeasantHotkey();

