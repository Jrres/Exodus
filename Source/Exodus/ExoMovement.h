// EXODUS - ship flight model on top of CharacterMovementComponent's networked Flying mode.
// Boost and Dash travel in the saved-move compressed flags, so they're client-predicted and
// server-verified like the engine's own jump/crouch. Gravity wells (black holes, planets) are applied
// identically on client and server from the deterministic universe, so they don't cause corrections.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ExoMovement.generated.h"

class AExoShip;

UCLASS()
class EXODUS_API UExoMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UExoMovement();

	uint8 bWantsBoost : 1;
	uint8 bWantsDash : 1;
	float DashCooldownLeft = 0.f;

	virtual float GetMaxSpeed() const override;
	virtual float GetMaxAcceleration() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;

protected:
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;
	virtual void PhysFlying(float DeltaTime, int32 Iterations) override;

	AExoShip* GetShip() const;
};

class FSavedMove_Exo : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	uint8 bSavedBoost : 1;
	uint8 bSavedDash : 1;

	FSavedMove_Exo() : bSavedBoost(0), bSavedDash(0) {}

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;
};

class FNetworkPredictionData_Client_Exo : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;
	FNetworkPredictionData_Client_Exo(const UCharacterMovementComponent& ClientMovement) : Super(ClientMovement) {}
	virtual FSavedMovePtr AllocateNewMove() override;
};
