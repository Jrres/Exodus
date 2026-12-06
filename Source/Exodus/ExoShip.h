// EXODUS - the player's spacecraft. Server-authoritative; owner client predicts movement.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ExoTypes.h"
#include "ExoWorldGen.h"
#include "ExoShip.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UExoMovement;
class AExoUniverse;

UCLASS()
class EXODUS_API AExoShip : public ACharacter
{
	GENERATED_BODY()

public:
	AExoShip(const FObjectInitializer& ObjectInitializer);

	// ---------------------------------------------------------------- replicated to everyone
	UPROPERTY(ReplicatedUsing = OnRep_Comp, BlueprintReadOnly, Category = "Exodus") TArray<uint8> Comp;
	UPROPERTY(ReplicatedUsing = OnRep_Comp, BlueprintReadOnly, Category = "Exodus") int32 Level = 1;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") int32 ShipClass = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") float Hull = 100.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") float Shield = 30.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") float Fuel = 100.f;
	UPROPERTY(ReplicatedUsing = OnRep_Dead, BlueprintReadOnly, Category = "Exodus") bool bDead = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") bool bCharging = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") bool bRecalling = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") FString PilotName;

	// ---------------------------------------------------------------- replicated to the owner only
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") FExoInventory Cargo;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") FExoInventory Vault;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") int32 Xp = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") int32 Kills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") int32 NpcKills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") int32 Deaths = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") int32 MaxTier = 0;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") bool bDocked = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") TArray<FString> Warnings;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus") FExoHarvestInfo Harvest;
	UPROPERTY(Replicated) float MissileReadyAt = 0.f;
	UPROPERTY(Replicated) float RecallReadyAt = 0.f;
	UPROPERTY(Replicated) float JumpReadyAt = 0.f;
	UPROPERTY(Replicated) float ChargeEndAt = 0.f;
	UPROPERTY(Replicated) float RecallEndAt = 0.f;
	UPROPERTY(Replicated) float RespawnAt = 0.f;
	UPROPERTY(Replicated) float LastHitAt = -100.f;
	TArray<FString> Found; // server only (saved)

	/** Derived from Comp + Level on every machine. */
	FExoShipStats Stats;

	// ---------------------------------------------------------------- API
	bool IsDead() const { return bDead; }
	bool IsInSafeZone() const;
	int32 GetTier() const;
	FRotator GetAimRotation() const;
	UExoMovement* GetExoMovement() const;
	float Now() const;

	void Notify(const FString& Text, const FLinearColor& Color = FLinearColor(0.56f, 0.89f, 1.f));
	void GainXp(int32 Amount);
	/** Moves as much of Items as fits into the tank/cargo. Items is left holding what didn't fit. */
	int32 GiveItems(FExoInventory& Items);
	bool CanTakeLoot(const FExoInventory& Items) const;
	void LoadProfile(const FExoProfile& P);
	FExoProfile MakeProfile() const;
	void RecalcStats();
	bool CanDash() const;
	void OnDashed();
	/** Black holes and planets drag you in. Same result on client and server (deterministic). */
	FVector GetGravityDrift(const FVector& Location) const;

	// ---------------------------------------------------------------- input (local player)
	void InputFire(bool bOn);
	void InputMissiles(bool bOn);
	void InputHarvest(bool bOn);
	void InputBoost(bool bOn);
	void InputDash();
	void InputRecall();
	void InputHyperjump();
	void InputCraft(EExoSlot Slot);
	void InputZoom(float Delta);

	UFUNCTION(Server, Reliable) void ServerSetFiring(bool bOn);
	UFUNCTION(Server, Reliable) void ServerSetMissiles(bool bOn);
	UFUNCTION(Server, Reliable) void ServerSetHarvest(bool bOn);
	UFUNCTION(Server, Reliable) void ServerRecall();
	UFUNCTION(Server, Reliable) void ServerHyperjump();
	UFUNCTION(Server, Reliable) void ServerCraft(EExoSlot Slot);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShot(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Dir, uint8 Count, EExoShot Kind, AActor* Homing, uint8 WeaponLevel);

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Exodus") TObjectPtr<USpringArmComponent> Boom;
	UPROPERTY(VisibleAnywhere, Category = "Exodus") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, Category = "Exodus") TObjectPtr<USceneComponent> VisualRoot;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Flames;

	UFUNCTION() void OnRep_Comp();
	UFUNCTION() void OnRep_Dead();

private:
	void RebuildVisual();
	void UpdateVisual(float DeltaSeconds);
	void ServerTickShip(float DeltaSeconds);
	void ApplyEnvironment(float DeltaSeconds);
	void UpdateHarvest(float DeltaSeconds);
	void EnvDamage(float Amount, const FString& Cause);
	void Die(AActor* Killer, const FString& Cause);
	void Respawn();
	void TeleportToArk();
	void Discover(const FExoBodyData& Body);
	void FireGuns(bool bAuthoritative);
	void FireMissiles();
	void SpawnShots(const FVector& Origin, const FVector& Dir, int32 Count, EExoShot Kind, AActor* Homing, bool bAuthoritative, int32 WeaponLevel);
	AActor* FindMissileTarget() const;
	void Fx(int32 Kind, float Size, const FLinearColor& Color) const;

	bool bWantsFire = false;
	bool bWantsMissiles = false;
	bool bWantsHarvest = false;
	bool bWasDocked = false;
	float NextFireAt = 0.f;
	float LocalNextFireAt = 0.f;
	float IFrameUntil = 0.f;
	float HarvestAccum = 0.f;
	float FullMsgAt = -100.f;
	float BankRoll = 0.f;
	int32 BuiltVisualKey = -1;
	float TargetArmLength = 1500.f;
};
