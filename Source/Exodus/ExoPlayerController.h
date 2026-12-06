// EXODUS - input (Enhanced Input, built at runtime so no input assets are needed), the message feed,
// and the hangar / galaxy map / help screens.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "ExoTypes.h"
#include "ExoPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class AExoShip;

struct FExoFeedLine
{
	FString Text;
	FLinearColor Color;
	float Time = 0.f;
};

struct FExoPickupLine
{
	EExoRes Res = EExoRes::Iron;
	int32 Amount = 0;
	float Time = 0.f;
};

UCLASS(Config = Game)
class EXODUS_API AExoPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AExoPlayerController();

	UPROPERTY(Config, EditAnywhere, Category = "Exodus") float MouseSensitivity = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Exodus") bool bInvertY = false;

	UFUNCTION(Client, Reliable) void ClientFeed(const FString& Text, FLinearColor Color);
	UFUNCTION(Client, Unreliable) void ClientPickup(EExoRes Res, int32 Amount);

	AExoShip* GetShip() const;

	// UI state read by the HUD
	bool bHangar = false;
	bool bMap = false;
	bool bHelp = false;
	float MapZoom = 1.f;
	TArray<FExoFeedLine> Feed;
	TArray<FExoPickupLine> Pickups;

	void ToggleHangar();
	void ToggleMap();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	void BuildInput();
	void ApplyUiMode();
	float LocalTime() const;

	void OnMove(const FInputActionValue& V);
	void OnLook(const FInputActionValue& V);
	void OnFireStart(const FInputActionValue& V);
	void OnFireStop(const FInputActionValue& V);
	void OnMissileStart(const FInputActionValue& V);
	void OnMissileStop(const FInputActionValue& V);
	void OnBoostStart(const FInputActionValue& V);
	void OnBoostStop(const FInputActionValue& V);
	void OnHarvestStart(const FInputActionValue& V);
	void OnHarvestStop(const FInputActionValue& V);
	void OnDash(const FInputActionValue& V);
	void OnRecall(const FInputActionValue& V);
	void OnJump(const FInputActionValue& V);
	void OnHangar(const FInputActionValue& V);
	void OnMap(const FInputActionValue& V);
	void OnHelp(const FInputActionValue& V);
	void OnZoom(const FInputActionValue& V);
	void OnEscape(const FInputActionValue& V);

	UPROPERTY() TObjectPtr<UInputMappingContext> Context;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> FireAction;
	UPROPERTY() TObjectPtr<UInputAction> MissileAction;
	UPROPERTY() TObjectPtr<UInputAction> BoostAction;
	UPROPERTY() TObjectPtr<UInputAction> HarvestAction;
	UPROPERTY() TObjectPtr<UInputAction> DashAction;
	UPROPERTY() TObjectPtr<UInputAction> RecallAction;
	UPROPERTY() TObjectPtr<UInputAction> JumpAction;
	UPROPERTY() TObjectPtr<UInputAction> HangarAction;
	UPROPERTY() TObjectPtr<UInputAction> MapAction;
	UPROPERTY() TObjectPtr<UInputAction> HelpAction;
	UPROPERTY() TObjectPtr<UInputAction> ZoomAction;
	UPROPERTY() TObjectPtr<UInputAction> EscapeAction;
};
