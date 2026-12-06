#include "ExoMovement.h"
#include "ExoShip.h"
#include "GameFramework/Character.h"

UExoMovement::UExoMovement()
{
	bWantsBoost = false;
	bWantsDash = false;
	DefaultLandMovementMode = MOVE_Flying;
	DefaultWaterMovementMode = MOVE_Flying;
	GravityScale = 0.f;
	MaxFlySpeed = 2800.f;
	MaxAcceleration = 6000.f;
	BrakingDecelerationFlying = 3000.f;
	bOrientRotationToMovement = false;
	bUseControllerDesiredRotation = false;
	NavAgentProps.bCanFly = true;
	bCheatFlying = false;
	// Space ships move fast; give the network a little more slack before correcting.
	NetworkMaxSmoothUpdateDistance = 5000.f;
	NetworkNoSmoothUpdateDistance = 12000.f;
}

AExoShip* UExoMovement::GetShip() const { return Cast<AExoShip>(CharacterOwner); }

float UExoMovement::GetMaxSpeed() const
{
	const AExoShip* Ship = GetShip();
	if (!Ship || MovementMode != MOVE_Flying) return Super::GetMaxSpeed();
	if (Ship->bDead) return 0.f;
	float S = Ship->Stats.MaxSpeed;
	if (bWantsBoost && Ship->Fuel > 0.f) S *= Ship->Stats.BoostMult;
	if (Ship->bCharging) S *= 0.3f;
	if (Ship->bRecalling) S *= 0.25f;
	return S;
}

float UExoMovement::GetMaxAcceleration() const
{
	const AExoShip* Ship = GetShip();
	if (!Ship) return Super::GetMaxAcceleration();
	return Ship->Stats.Accel * ((bWantsBoost && Ship->Fuel > 0.f) ? 1.5f : 1.f);
}

void UExoMovement::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsBoost = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsDash = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

void UExoMovement::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);
	DashCooldownLeft = FMath::Max(0.f, DashCooldownLeft - DeltaSeconds);
	AExoShip* Ship = GetShip();
	if (bWantsDash && Ship && DashCooldownLeft <= 0.f && Ship->CanDash())
	{
		const FVector Dir = Acceleration.IsNearlyZero() ? Ship->GetAimRotation().Vector() : Acceleration.GetSafeNormal();
		Velocity += Dir * Ship->Stats.DashImpulse;
		DashCooldownLeft = Ship->Stats.DashCooldown;
		if (CharacterOwner->HasAuthority()) Ship->OnDashed();
	}
	bWantsDash = false;
}

void UExoMovement::PhysFlying(float DeltaTime, int32 Iterations)
{
	Super::PhysFlying(DeltaTime, Iterations);
	AExoShip* Ship = GetShip();
	if (!Ship || !UpdatedComponent || DeltaTime <= 0.f) return;
	const FVector Drift = Ship->GetGravityDrift(UpdatedComponent->GetComponentLocation()) * DeltaTime;
	if (!Drift.IsNearlyZero())
	{
		FHitResult Hit;
		SafeMoveUpdatedComponent(Drift, UpdatedComponent->GetComponentQuat(), true, Hit);
	}
}

FNetworkPredictionData_Client* UExoMovement::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UExoMovement* Mutable = const_cast<UExoMovement*>(this);
		Mutable->ClientPredictionData = new FNetworkPredictionData_Client_Exo(*this);
	}
	return ClientPredictionData;
}

// ---------------------------------------------------------------------------------------------

void FSavedMove_Exo::Clear()
{
	Super::Clear();
	bSavedBoost = false;
	bSavedDash = false;
}

uint8 FSavedMove_Exo::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedBoost) Result |= FLAG_Custom_0;
	if (bSavedDash) Result |= FLAG_Custom_1;
	return Result;
}

bool FSavedMove_Exo::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FSavedMove_Exo* Other = static_cast<const FSavedMove_Exo*>(NewMove.Get());
	if (bSavedBoost != Other->bSavedBoost || bSavedDash || Other->bSavedDash) return false;
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FSavedMove_Exo::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const UExoMovement* M = Cast<UExoMovement>(C->GetCharacterMovement()))
	{
		bSavedBoost = M->bWantsBoost;
		bSavedDash = M->bWantsDash;
	}
}

void FSavedMove_Exo::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (UExoMovement* M = Cast<UExoMovement>(C->GetCharacterMovement()))
	{
		M->bWantsBoost = bSavedBoost;
		M->bWantsDash = bSavedDash;
	}
}

FSavedMovePtr FNetworkPredictionData_Client_Exo::AllocateNewMove()
{
	return FSavedMovePtr(new FSavedMove_Exo());
}
