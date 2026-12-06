// EXODUS - all game balance in one place: resources, regions, components, recipes, enemies.
#pragma once

#include "CoreMinimal.h"
#include "ExoTypes.h"

struct FExoResInfo
{
	const TCHAR* Name;
	FLinearColor Color;
	int32 Tier;
};

// Regions are concentric rings around the Ark (world origin), measured in the XY plane.
struct FExoZone
{
	int32 Tier;
	const TCHAR* Name;
	const TCHAR* Sub;
	double OuterRadius;
	int32 Radiation;
	bool bSafe;
	FLinearColor Tint;
};

struct FExoSlotInfo
{
	const TCHAR* Name;
	const TCHAR* Desc;
	int32 Pref;    // which of the tier's two signature resources this slot uses most
	int32 Offset;  // tier offset (hyperdrive starts needing Tier II materials)
	int32 Max;     // max level
	bool bFuel;    // recipe also needs fuel
};

struct FExoNpcInfo
{
	const TCHAR* Name;
	int32 BaseTier;
	float Hp;
	float Speed;
	float Damage;
	float FireRate;   // shots / sec (0 = melee)
	float Range;
	float Radius;
	FLinearColor Color;
	float Xp;
	int32 Loot;
	float BoltSpeed;
	bool bMelee;
	bool bStatic;
	bool bMissiles;
	int32 Spread;
};

namespace ExoData
{
	// World scale (Unreal units, 1uu = 1cm).
	constexpr double SectorSize = 25000.0;
	constexpr double ArkDockRadius = 2600.0;
	constexpr double StationClearRadius = 15000.0;
	constexpr double ViewRadius = 60000.0;

	const FExoResInfo& Res(EExoRes R);
	FString ResName(EExoRes R);

	const TArray<FExoZone>& Zones();
	const FExoZone& ZoneForRadius(double R);
	const FExoZone& ZoneAt(const FVector& P);
	double SafeRadius();

	const FExoSlotInfo& Slot(EExoSlot S);
	int32 SlotMax(EExoSlot S);
	/** Resources needed to upgrade slot S to level L. */
	TArray<TPair<EExoRes, int32>> UpgradeCost(EExoSlot S, int32 L);
	/** Region tier whose materials an upgrade to level L needs. */
	int32 UpgradeTier(EExoSlot S, int32 L);
	FString MarkName(int32 L);

	EExoRes PickResource(FRandomStream& Rng, int32 Tier);
	void RollLoot(FRandomStream& Rng, int32 Tier, int32 Size, FExoInventory& Out);

	int32 XpForLevel(int32 Level);
	FExoShipStats ComputeStats(const TArray<uint8>& Comp, int32 PilotLevel);
	int32 ShipClass(const TArray<uint8>& Comp);
	FLinearColor ClassColor(int32 Class);

	const FExoNpcInfo& Npc(EExoNpc T);
	EExoNpc PickNpcForTier(FRandomStream& Rng, int32 Tier);
}
