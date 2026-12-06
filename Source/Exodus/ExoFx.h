// EXODUS - short-lived local visual effect (explosions, hits, warps). Never replicated.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExoUniverse.h"
#include "ExoFx.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

UCLASS(NotPlaceable)
class EXODUS_API AExoFx : public AActor
{
	GENERATED_BODY()

public:
	AExoFx();
	void Init(float InSize, const FLinearColor& InColor, EExoFx InKind);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	TArray<FVector> Velocities;
	float Age = 0.f;
	float Life = 0.6f;
	float Size = 100.f;
	float LightBase = 0.f;
	EExoFx Kind = EExoFx::Explosion;
};
