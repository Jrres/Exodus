// EXODUS - bolts and homing missiles. Never replicated: the server spawns authoritative ones that deal
// damage, every client spawns cosmetic copies from a multicast (the shooter predicts its own bolts).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExoTypes.h"
#include "ExoProjectile.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

UCLASS(NotPlaceable)
class EXODUS_API AExoProjectile : public AActor
{
	GENERATED_BODY()

public:
	AExoProjectile();

	static AExoProjectile* Fire(UWorld* World, AActor* Shooter, const FVector& Origin, const FVector& Velocity, EExoShot Kind,
		float Damage, float MineMult, AActor* Homing, bool bAuthoritative, int32 WeaponLevel, float MaxRange = 0.f);

	virtual void Tick(float DeltaSeconds) override;

private:
	void Impact(const FHitResult& Hit);
	bool IsEnemyShot() const { return Kind == EExoShot::EnemyBolt || Kind == EExoShot::EnemyMissile; }
	bool IsMissile() const { return Kind == EExoShot::Missile || Kind == EExoShot::EnemyMissile; }

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;

	TWeakObjectPtr<AActor> Shooter;
	TWeakObjectPtr<AActor> Homing;
	FVector Velocity = FVector::ZeroVector;
	EExoShot Kind = EExoShot::Bolt;
	FLinearColor Color = FLinearColor::White;
	float Damage = 0.f;
	float MineMult = 1.f;
	float Life = 2.f;
	float Age = 0.f;
	bool bAuthoritative = false;
};
