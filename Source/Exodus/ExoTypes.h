// EXODUS - shared enums and structs.
#pragma once

#include "CoreMinimal.h"
#include "ExoTypes.generated.h"

// Every resource in the galaxy. Order matters: index == array slot in FExoInventory.
UENUM(BlueprintType)
enum class EExoRes : uint8
{
	Iron, Copper, Fuel, Titanium, Silicon, Iridium, Plasma, Xenotech, Quantum, DarkMatter, VoidShard,
	MAX UMETA(Hidden)
};
static constexpr int32 ExoNumRes = (int32)EExoRes::MAX;

// Ship component slots. Each has a level 0 (stock) .. max (Mk VI).
UENUM(BlueprintType)
enum class EExoSlot : uint8
{
	Hull, Shield, Weapons, Missiles, Thrusters, Aero, Cargo, Mining, Hazard, Scanner, Hyperdrive,
	MAX UMETA(Hidden)
};
static constexpr int32 ExoNumSlots = (int32)EExoSlot::MAX;

UENUM(BlueprintType)
enum class EExoNpc : uint8
{
	Drone, Raider, Swarmer, Hunter, Warden, Leviathan, Sentinel,
	MAX UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EExoBody : uint8 { Planet, Star, BlackHole };

UENUM(BlueprintType)
enum class EExoSite : uint8 { Ruin, Wreck };

UENUM(BlueprintType)
enum class EExoLootKind : uint8 { Ore, Crate, Cache };

UENUM(BlueprintType)
enum class EExoShot : uint8 { Bolt, Missile, EnemyBolt, EnemyMissile };

// A bag of resources. Fixed-size array so it replicates and saves cheaply.
USTRUCT(BlueprintType)
struct FExoInventory
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly)
	TArray<int32> Counts;

	FExoInventory() { Counts.Init(0, ExoNumRes); }

	void Fix() { if (Counts.Num() != ExoNumRes) Counts.SetNumZeroed(ExoNumRes); }
	int32 Get(EExoRes R) const { return Counts.IsValidIndex((int32)R) ? Counts[(int32)R] : 0; }
	void Add(EExoRes R, int32 N) { Fix(); Counts[(int32)R] = FMath::Max(0, Counts[(int32)R] + N); }
	int32 Total() const { int32 T = 0; for (int32 C : Counts) T += C; return T; }
	bool IsEmpty() const { return Total() <= 0; }
	void Clear() { Counts.Init(0, ExoNumRes); }
	void AddAll(const FExoInventory& O) { Fix(); for (int32 i = 0; i < ExoNumRes; i++) Counts[i] += O.Get((EExoRes)i); }
};

// Derived ship numbers, computed from component levels + pilot level.
USTRUCT(BlueprintType)
struct FExoShipStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) float MaxHull = 100;
	UPROPERTY(BlueprintReadOnly) float Armor = 0;
	UPROPERTY(BlueprintReadOnly) float MaxShield = 30;
	UPROPERTY(BlueprintReadOnly) float ShieldRegen = 5;
	UPROPERTY(BlueprintReadOnly) float ShieldDelay = 3;
	UPROPERTY(BlueprintReadOnly) float MaxSpeed = 2800;
	UPROPERTY(BlueprintReadOnly) float Accel = 6000;
	UPROPERTY(BlueprintReadOnly) float Braking = 3000;
	UPROPERTY(BlueprintReadOnly) float BoostMult = 1.55f;
	UPROPERTY(BlueprintReadOnly) float DashImpulse = 5000;
	UPROPERTY(BlueprintReadOnly) float DashCooldown = 3;
	UPROPERTY(BlueprintReadOnly) float FuelCap = 100;
	UPROPERTY(BlueprintReadOnly) int32 Guns = 1;
	UPROPERTY(BlueprintReadOnly) float Damage = 9;
	UPROPERTY(BlueprintReadOnly) float FireRate = 5;
	UPROPERTY(BlueprintReadOnly) float BoltSpeed = 18000;
	UPROPERTY(BlueprintReadOnly) int32 MissileCount = 0;
	UPROPERTY(BlueprintReadOnly) float MissileDamage = 0;
	UPROPERTY(BlueprintReadOnly) float MissileCooldown = 4;
	UPROPERTY(BlueprintReadOnly) int32 Cargo = 60;
	UPROPERTY(BlueprintReadOnly) float MineMult = 1;
	UPROPERTY(BlueprintReadOnly) float YieldMult = 1;
	UPROPERTY(BlueprintReadOnly) int32 Hazard = 0;
	UPROPERTY(BlueprintReadOnly) float Radar = 40000;
	UPROPERTY(BlueprintReadOnly) bool bGenesis = false;
	UPROPERTY(BlueprintReadOnly) int32 Hyper = 0;
	UPROPERTY(BlueprintReadOnly) float HyperRange = 0;
	UPROPERTY(BlueprintReadOnly) float HyperCooldown = 40;
	UPROPERTY(BlueprintReadOnly) float HyperFuel = 35;
};

// Persistent pilot data (saved on the server).
USTRUCT(BlueprintType)
struct FExoProfile
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) TArray<uint8> Comp;
	UPROPERTY(SaveGame) FExoInventory Vault;
	UPROPERTY(SaveGame) FExoInventory Cargo;
	UPROPERTY(SaveGame) int32 Xp = 0;
	UPROPERTY(SaveGame) int32 Level = 1;
	UPROPERTY(SaveGame) int32 Kills = 0;
	UPROPERTY(SaveGame) int32 NpcKills = 0;
	UPROPERTY(SaveGame) int32 Deaths = 0;
	UPROPERTY(SaveGame) int32 MaxTier = 0;
	UPROPERTY(SaveGame) TArray<FString> Found;
};

USTRUCT(BlueprintType)
struct FExoDiscovery
{
	GENERATED_BODY()
	UPROPERTY(SaveGame, BlueprintReadOnly) FString Name;
	UPROPERTY(SaveGame, BlueprintReadOnly) FString By;
	UPROPERTY(SaveGame, BlueprintReadOnly) FVector Location = FVector::ZeroVector;
	UPROPERTY(SaveGame, BlueprintReadOnly) FString BodyId;
};

// Identifies one procedurally generated thing: sector X/Y + index inside the sector.
USTRUCT(BlueprintType)
struct FExoThingId
{
	GENERATED_BODY()
	UPROPERTY() int32 SX = 0;
	UPROPERTY() int32 SY = 0;
	UPROPERTY() int32 Index = 0;

	FExoThingId() {}
	FExoThingId(int32 X, int32 Y, int32 I) : SX(X), SY(Y), Index(I) {}
	bool operator==(const FExoThingId& O) const { return SX == O.SX && SY == O.SY && Index == O.Index; }
	FString ToString() const { return FString::Printf(TEXT("%d_%d_%d"), SX, SY, Index); }
	friend uint32 GetTypeHash(const FExoThingId& T) { return HashCombine(HashCombine(GetTypeHash(T.SX), GetTypeHash(T.SY)), GetTypeHash(T.Index)); }
};

// What the HUD shows when you're near something you can extract from (owner-only replicated).
USTRUCT(BlueprintType)
struct FExoHarvestInfo
{
	GENERATED_BODY()
	UPROPERTY() bool bValid = false;
	UPROPERTY() bool bActive = false;
	UPROPERTY() FString Name;
	UPROPERTY() uint8 ResA = 0;
	UPROPERTY() uint8 ResB = 0;
	UPROPERTY() int32 Stock = 0;

	bool operator==(const FExoHarvestInfo& O) const { return bValid == O.bValid && bActive == O.bActive && Name == O.Name && ResA == O.ResA && ResB == O.ResB && Stock == O.Stock; }
};
