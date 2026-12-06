// EXODUS - deterministic procedural universe.
// Space is an infinite grid of sectors in the galactic (XY) plane. Every machine generates the
// same sector from (Seed, X, Y), so the universe itself is never sent over the network - only
// changes to it (mined asteroids, opened ruins) are replicated.
#pragma once

#include "CoreMinimal.h"
#include "ExoTypes.h"

struct FExoAsteroidData
{
	FVector Location;
	FVector Scale;
	FRotator Rotation;
	float Radius;
	EExoRes Res;
	float MaxHp;
};

struct FExoBodyData
{
	EExoBody Type;
	FVector Location;
	float Radius;
	FString Name;
	FLinearColor C1;
	FLinearColor C2;
	EExoRes ResA;
	EExoRes ResB;
	bool bHabitable = false;
	bool bRing = false;
	int32 Heat = 0;        // stars: plating level needed to stay safe
	float Pull = 0;        // black holes: gravity reach
	FString Id;
};

struct FExoSiteData
{
	EExoSite Type;
	FVector Location;
	int32 Tier;
	int32 Size;
	TArray<FTransform> Pieces;
};

struct FExoSectorData
{
	FIntPoint Key;
	int32 Tier = 0;
	TArray<FExoAsteroidData> Asteroids;
	TArray<FExoBodyData> Bodies;
	TArray<FExoSiteData> Sites;
};

namespace ExoWorldGen
{
	uint32 Hash(int32 Seed, int32 X, int32 Y);
	FIntPoint SectorOf(const FVector& P);
	FVector SectorCenter(FIntPoint Key);
	bool IsHabitable(int32 Seed, FIntPoint Key);
	TSharedRef<FExoSectorData> Generate(int32 Seed, FIntPoint Key);
	/** Search outward ring by ring for the nearest habitable world (Genesis Scanner). */
	bool FindNearestHabitable(int32 Seed, const FVector& From, int32 MaxRing, FVector& OutLocation);
}
