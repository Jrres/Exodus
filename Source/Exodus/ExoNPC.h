// EXODUS - PvE enemies: rogue drones, raiders, alien swarmers, hunters, wardens, void leviathans,
// and ruin sentinels. Server-driven AI; movement replicated and smoothed on clients.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExoTypes.h"
#include "ExoData.h"
#include "ExoNPC.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class AExoShip;

UCLASS(NotPlaceable)
class EXODUS_API AExoNPC : public AActor
{
	GENERATED_BODY()

public:
	AExoNPC();

	static AExoNPC* SpawnNpc(UWorld* World, EExoNpc InType, const FVector& Location, int32 InTier);

	UPROPERTY(Replicated) EExoNpc Type = EExoNpc::Drone;
	UPROPERTY(Replicated) int32 Tier = 1;
	UPROPERTY(Replicated) float Hp = 50.f;
	UPROPERTY(Replicated) float MaxHp = 50.f;

	const FExoNpcInfo& Info() const { return ExoData::Npc(Type); }
	float GetRadius() const { return Info().Radius; }

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShot(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Dir, uint8 Count, EExoShot Kind, AActor* Homing);

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	void BuildVisual();
	void ServerThink(float DeltaSeconds);
	void Fire(const FVector& Dir);
	void SpawnShots(const FVector& Origin, const FVector& Dir, int32 Count, EExoShot Kind, AActor* Homing, bool bAuthoritative);
	void Die();

	UPROPERTY() TObjectPtr<USphereComponent> Collision;
	UPROPERTY() TObjectPtr<USceneComponent> VisualRoot;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	TWeakObjectPtr<AExoShip> Target;
	TWeakObjectPtr<AExoShip> LastDamager;
	FVector Velocity = FVector::ZeroVector;
	FVector Home = FVector::ZeroVector;
	float Damage = 6.f;
	float FireCd = 1.f;
	float RetargetCd = 0.f;
	float Orbit = 1.f;
	float Spin = 0.f;
	int32 Shots = 0;
};
