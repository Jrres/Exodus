// EXODUS - one streamed chunk of space. Spawned locally on each machine (never replicated) from
// deterministic sector data: asteroid fields (instanced, with collision), planets, stars, black holes, ruins.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExoWorldGen.h"
#include "ExoSector.generated.h"

class AExoUniverse;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

UCLASS(NotPlaceable)
class EXODUS_API AExoSector : public AActor
{
	GENERATED_BODY()

public:
	AExoSector();

	void Build(TSharedPtr<FExoSectorData> InData, AExoUniverse* Universe);
	void SetAsteroidHidden(int32 Index, bool bHidden);
	void SetSiteActive(int32 Index, bool bActive);
	/** Maps a trace hit on one of our instanced asteroid components back to the asteroid index, or INDEX_NONE. */
	int32 AsteroidFromHit(const UPrimitiveComponent* Comp, int32 Item) const;

	virtual void Tick(float DeltaSeconds) override;

	FIntPoint Key;
	TSharedPtr<FExoSectorData> Data;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> AsteroidIsms;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Spinners;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> SiteGlows;

	TArray<TArray<int32>> IsmToAsteroid;  // [ism][instance] -> asteroid index
	TArray<FIntPoint> AsteroidSlot;        // asteroid -> (ism, instance)
	TArray<bool> AsteroidHidden;
	TArray<int32> SiteGlowOwner;           // glow part -> site index
	TArray<bool> SiteActive;
};
