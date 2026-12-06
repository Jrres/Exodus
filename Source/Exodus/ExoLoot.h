// EXODUS - floating loot: ore chunks from asteroids, crates from destroyed ships, caches in ruins.
// Pulled toward nearby ships (magnet) and collected automatically.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExoTypes.h"
#include "ExoLoot.generated.h"

class UStaticMeshComponent;

UCLASS(NotPlaceable)
class EXODUS_API AExoLoot : public AActor
{
	GENERATED_BODY()

public:
	AExoLoot();

	static AExoLoot* SpawnLoot(UWorld* World, const FVector& Location, const FExoInventory& Items, EExoLootKind Kind, float Life, const FVector& Velocity);

	UPROPERTY(Replicated) EExoLootKind Kind = EExoLootKind::Ore;
	UPROPERTY(Replicated) uint8 MainRes = 0;
	UPROPERTY(Replicated) int32 Amount = 0;

	/** Server only: what's inside. */
	FExoInventory Items;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Spinner;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	FVector Velocity = FVector::ZeroVector;
	float Life = 60.f;
	float Age = 0.f;
	float SpinRate = 60.f;
};
