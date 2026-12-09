#pragma once
#include <windows.h>
#include <functional>

void InitFeatures();
bool IsGamePlaying();
int  GetGameState();
extern volatile bool g_isGamePlaying;
extern volatile bool g_isExiting;
void* GetCurrentPlayer();
void* GetPlayerWallet();
void* GetKingdomSingleton();
float GetLiveMonarchX();
void QueueAction(std::function<void()> act);

// Cheat Actions

void AddCoins(int count);
void DropCoins(int count);
void AddGems(int count);
void DropGems(int count);
void FillWallet();
void ClearPlayerBag();
void KillAllEnemies();
void DestroyAllPortals();
void RecruitAllVagrants();
void MaxArmy();
void DropTool(const char* toolType); // "Archer", "Builder", "Farmer", "Pike", "Katana", "Shield", "Javelin", or "Papyrus"
void DropShield();
void LaunchBoulder();

// Banker Vault & Coin Management
bool IsBankUnlocked();
int  GetBankVaultCoins();
void DepositToBankVault(int amount);
void WithdrawFromBankVault(int amount);
void SweepGroundCoinsToBank(bool silent = false);

// Army & Defense Management
extern int g_activeKnightSide;
void TransferKnightSquad(int fromSide, int toSide); // Side: -1 = Left (West), 1 = Right (East)
void ResetKnightSquadRally(); // Resets g_activeKnightSide = 0 and balances knights evenly between West and East
void RepairAllWalls();
void CompleteAndLaunchBoat();
void ClearForestNearWalls();
void CutSelectedTrees();
void UnmarkMarkedTrees(); // Cancel tree-chop marks and refund 1 coin per unmarked tree (Second Thoughts)
void CancelNearestConstruction(); // Cancel nearest in-progress building, restore pre-upgrade prefab, and refund coins
void SetAutoChopTrees(bool enable);
void EquipSpecialWeapon(int weaponType);
int  GetCurrentSpecialWeapon();
void TriggerSpecialWeapon();
void SetWalletCapacity(void* wallet, int cap);
void SetWalletCapacity1000(void* wallet);
void RefreshWalletCapacity();
void ApplyBagLimits();
void UpdateBuilderBuffs();
void UpdateInstantBuild();
void ApplyArtemisSettings(void* weaponComp);
void ApplyThorSettings(void* thorComp);
void RefreshThorSettings();
void UpdateActiveBagCoinsScale();
void ReapplySpecialWeaponSettings();
void RefreshRaSettings();
int  GetActiveBiomeIndex();
void ResetCheatsToVanilla();
void ResetBankCache();
void RemoteBuyShopUnit(int shopKind); // 0=Archer, 1=Worker, 2=Farmer, 3=Pike/Ninja/Javelin, 4=Explosive Barrel, 5=Knight Banner, 6=Iron Sword
void SummonMountNearX(float worldX);
void LaunchSquadAssaultAtX(float worldX, float castleX);
