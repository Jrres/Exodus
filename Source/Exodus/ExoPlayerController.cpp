#include "ExoPlayerController.h"
#include "ExoShip.h"
#include "ExoHUD.h"
#include "ExoData.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Engine/LocalPlayer.h"

AExoPlayerController::AExoPlayerController()
{
	bShowMouseCursor = false;
}

AExoShip* AExoPlayerController::GetShip() const { return Cast<AExoShip>(GetPawn()); }

float AExoPlayerController::LocalTime() const { return GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f; }

namespace
{
	UInputAction* ExoMakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(Outer, FName(Name));
		A->ValueType = Type;
		return A;
	}

	UInputModifierSwizzleAxis* ExoSwizzle(UObject* Outer, EInputAxisSwizzle Order)
	{
		UInputModifierSwizzleAxis* M = NewObject<UInputModifierSwizzleAxis>(Outer);
		M->Order = Order;
		return M;
	}

	UInputModifierNegate* ExoNegate(UObject* Outer, bool bX = true, bool bY = true, bool bZ = true)
	{
		UInputModifierNegate* M = NewObject<UInputModifierNegate>(Outer);
		M->bX = bX; M->bY = bY; M->bZ = bZ;
		return M;
	}
}

void AExoPlayerController::BuildInput()
{
	if (Context) return;
	Context = NewObject<UInputMappingContext>(this, TEXT("IMC_Exodus"));

	MoveAction = ExoMakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis3D);
	LookAction = ExoMakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	FireAction = ExoMakeAction(this, TEXT("IA_Fire"), EInputActionValueType::Boolean);
	MissileAction = ExoMakeAction(this, TEXT("IA_Missiles"), EInputActionValueType::Boolean);
	BoostAction = ExoMakeAction(this, TEXT("IA_Boost"), EInputActionValueType::Boolean);
	HarvestAction = ExoMakeAction(this, TEXT("IA_Harvest"), EInputActionValueType::Boolean);
	DashAction = ExoMakeAction(this, TEXT("IA_Dash"), EInputActionValueType::Boolean);
	RecallAction = ExoMakeAction(this, TEXT("IA_Recall"), EInputActionValueType::Boolean);
	JumpAction = ExoMakeAction(this, TEXT("IA_Hyperjump"), EInputActionValueType::Boolean);
	HangarAction = ExoMakeAction(this, TEXT("IA_Hangar"), EInputActionValueType::Boolean);
	MapAction = ExoMakeAction(this, TEXT("IA_Map"), EInputActionValueType::Boolean);
	HelpAction = ExoMakeAction(this, TEXT("IA_Help"), EInputActionValueType::Boolean);
	ZoomAction = ExoMakeAction(this, TEXT("IA_Zoom"), EInputActionValueType::Axis1D);
	EscapeAction = ExoMakeAction(this, TEXT("IA_Back"), EInputActionValueType::Boolean);

	// Move: X = forward, Y = right, Z = up.
	Context->MapKey(MoveAction, EKeys::W);
	Context->MapKey(MoveAction, EKeys::S).Modifiers.Add(ExoNegate(this));
	Context->MapKey(MoveAction, EKeys::D).Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::YXZ));
	{
		FEnhancedActionKeyMapping& M = Context->MapKey(MoveAction, EKeys::A);
		M.Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::YXZ));
		M.Modifiers.Add(ExoNegate(this));
	}
	Context->MapKey(MoveAction, EKeys::SpaceBar).Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::ZYX));
	{
		FEnhancedActionKeyMapping& M = Context->MapKey(MoveAction, EKeys::LeftControl);
		M.Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::ZYX));
		M.Modifiers.Add(ExoNegate(this));
	}
	{
		FEnhancedActionKeyMapping& M = Context->MapKey(MoveAction, EKeys::C);
		M.Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::ZYX));
		M.Modifiers.Add(ExoNegate(this));
	}
	// Gamepad
	Context->MapKey(MoveAction, EKeys::Gamepad_LeftY);
	Context->MapKey(MoveAction, EKeys::Gamepad_LeftX).Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::YXZ));
	Context->MapKey(MoveAction, EKeys::Gamepad_RightShoulder).Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::ZYX));
	{
		FEnhancedActionKeyMapping& M = Context->MapKey(MoveAction, EKeys::Gamepad_LeftShoulder);
		M.Modifiers.Add(ExoSwizzle(this, EInputAxisSwizzle::ZYX));
		M.Modifiers.Add(ExoNegate(this));
	}

	Context->MapKey(LookAction, EKeys::Mouse2D);
	Context->MapKey(LookAction, EKeys::Gamepad_Right2D);

	Context->MapKey(FireAction, EKeys::LeftMouseButton);
	Context->MapKey(FireAction, EKeys::Gamepad_RightTrigger);
	Context->MapKey(MissileAction, EKeys::RightMouseButton);
	Context->MapKey(MissileAction, EKeys::Gamepad_LeftTrigger);
	Context->MapKey(BoostAction, EKeys::LeftShift);
	Context->MapKey(BoostAction, EKeys::Gamepad_LeftThumbstick);
	Context->MapKey(HarvestAction, EKeys::E);
	Context->MapKey(HarvestAction, EKeys::Gamepad_FaceButton_Left);
	Context->MapKey(DashAction, EKeys::F);
	Context->MapKey(DashAction, EKeys::Gamepad_FaceButton_Bottom);
	Context->MapKey(RecallAction, EKeys::R);
	Context->MapKey(RecallAction, EKeys::Gamepad_FaceButton_Top);
	Context->MapKey(JumpAction, EKeys::J);
	Context->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Right);
	Context->MapKey(HangarAction, EKeys::Tab);
	Context->MapKey(HangarAction, EKeys::Gamepad_Special_Right);
	Context->MapKey(MapAction, EKeys::M);
	Context->MapKey(MapAction, EKeys::Gamepad_Special_Left);
	Context->MapKey(HelpAction, EKeys::F1);
	Context->MapKey(HelpAction, EKeys::H);
	Context->MapKey(ZoomAction, EKeys::MouseWheelAxis);
	Context->MapKey(EscapeAction, EKeys::Escape);
}

void AExoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	BuildInput();
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EIC)
	{
		UE_LOG(LogTemp, Error, TEXT("Exodus needs Enhanced Input. Check Config/DefaultInput.ini (DefaultInputComponentClass)."));
		return;
	}
	EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AExoPlayerController::OnMove);
	EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &AExoPlayerController::OnLook);
	EIC->BindAction(FireAction, ETriggerEvent::Started, this, &AExoPlayerController::OnFireStart);
	EIC->BindAction(FireAction, ETriggerEvent::Completed, this, &AExoPlayerController::OnFireStop);
	EIC->BindAction(MissileAction, ETriggerEvent::Started, this, &AExoPlayerController::OnMissileStart);
	EIC->BindAction(MissileAction, ETriggerEvent::Completed, this, &AExoPlayerController::OnMissileStop);
	EIC->BindAction(BoostAction, ETriggerEvent::Started, this, &AExoPlayerController::OnBoostStart);
	EIC->BindAction(BoostAction, ETriggerEvent::Completed, this, &AExoPlayerController::OnBoostStop);
	EIC->BindAction(HarvestAction, ETriggerEvent::Started, this, &AExoPlayerController::OnHarvestStart);
	EIC->BindAction(HarvestAction, ETriggerEvent::Completed, this, &AExoPlayerController::OnHarvestStop);
	EIC->BindAction(DashAction, ETriggerEvent::Started, this, &AExoPlayerController::OnDash);
	EIC->BindAction(RecallAction, ETriggerEvent::Started, this, &AExoPlayerController::OnRecall);
	EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &AExoPlayerController::OnJump);
	EIC->BindAction(HangarAction, ETriggerEvent::Started, this, &AExoPlayerController::OnHangar);
	EIC->BindAction(MapAction, ETriggerEvent::Started, this, &AExoPlayerController::OnMap);
	EIC->BindAction(HelpAction, ETriggerEvent::Started, this, &AExoPlayerController::OnHelp);
	EIC->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &AExoPlayerController::OnZoom);
	EIC->BindAction(EscapeAction, ETriggerEvent::Started, this, &AExoPlayerController::OnEscape);
}

void AExoPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	BuildInput();
	if (ULocalPlayer* LP = GetLocalPlayer())
		if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			Sub->AddMappingContext(Context, 0);
	ApplyUiMode();
}

void AExoPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	const float T = LocalTime();
	Feed.RemoveAll([T](const FExoFeedLine& L) { return T - L.Time > 9.f; });
	Pickups.RemoveAll([T](const FExoPickupLine& L) { return T - L.Time > 2.5f; });
}

void AExoPlayerController::ClientFeed_Implementation(const FString& Text, FLinearColor Color)
{
	Feed.Add({ Text, Color, LocalTime() });
	if (Feed.Num() > 7) Feed.RemoveAt(0);
}

void AExoPlayerController::ClientPickup_Implementation(EExoRes Res, int32 Amount)
{
	const float T = LocalTime();
	for (FExoPickupLine& L : Pickups) if (L.Res == Res) { L.Amount += Amount; L.Time = T; return; }
	Pickups.Add({ Res, Amount, T });
}

void AExoPlayerController::ApplyUiMode()
{
	const bool bCursor = bHangar || bMap;
	bShowMouseCursor = bCursor;
	SetIgnoreLookInput(bCursor);
	if (bCursor)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

void AExoPlayerController::ToggleHangar() { bHangar = !bHangar; if (bHangar) bMap = false; ApplyUiMode(); }
void AExoPlayerController::ToggleMap() { bMap = !bMap; if (bMap) bHangar = false; ApplyUiMode(); }

// ------------------------------------------------------------------------------- actions

void AExoPlayerController::OnMove(const FInputActionValue& V)
{
	AExoShip* Ship = GetShip();
	if (!Ship || Ship->IsDead()) return;
	const FVector In = V.Get<FVector>();
	const FRotator R = GetControlRotation();
	const FRotationMatrix M(R);
	// Free 6-DOF flight: forward is wherever you're looking.
	Ship->AddMovementInput(M.GetUnitAxis(EAxis::X), In.X);
	Ship->AddMovementInput(M.GetUnitAxis(EAxis::Y), In.Y);
	Ship->AddMovementInput(M.GetUnitAxis(EAxis::Z), In.Z);
}

void AExoPlayerController::OnLook(const FInputActionValue& V)
{
	if (bHangar || bMap) return;
	if (IsLookInputIgnored()) return;
	const FVector2D In = V.Get<FVector2D>() * MouseSensitivity * 2.5f;
	// Written straight into RotationInput so the legacy input scales in Project Settings don't flip the axis.
	// Positive mouse Y (moving the mouse forward) pitches the nose up.
	RotationInput.Yaw += In.X;
	RotationInput.Pitch += bInvertY ? -In.Y : In.Y;
}

void AExoPlayerController::OnFireStart(const FInputActionValue& V)
{
	if (bHangar)
	{
		float X, Y;
		if (GetMousePosition(X, Y))
			if (AExoHUD* H = Cast<AExoHUD>(GetHUD()))
			{
				int32 Slot = H->HangarHitTest(FVector2D(X, Y));
				if (Slot == -2) { ToggleHangar(); return; }
				if (Slot >= 0 && GetShip()) GetShip()->InputCraft((EExoSlot)Slot);
			}
		return;
	}
	if (bMap) return;
	if (AExoShip* S = GetShip()) S->InputFire(true);
}
void AExoPlayerController::OnFireStop(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputFire(false); }
void AExoPlayerController::OnMissileStart(const FInputActionValue& V) { if (!bHangar && !bMap) if (AExoShip* S = GetShip()) S->InputMissiles(true); }
void AExoPlayerController::OnMissileStop(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputMissiles(false); }
void AExoPlayerController::OnBoostStart(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputBoost(true); }
void AExoPlayerController::OnBoostStop(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputBoost(false); }
void AExoPlayerController::OnHarvestStart(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputHarvest(true); }
void AExoPlayerController::OnHarvestStop(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputHarvest(false); }
void AExoPlayerController::OnDash(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputDash(); }
void AExoPlayerController::OnRecall(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputRecall(); }
void AExoPlayerController::OnJump(const FInputActionValue& V) { if (AExoShip* S = GetShip()) S->InputHyperjump(); }
void AExoPlayerController::OnHangar(const FInputActionValue& V) { ToggleHangar(); }
void AExoPlayerController::OnMap(const FInputActionValue& V) { ToggleMap(); }
void AExoPlayerController::OnHelp(const FInputActionValue& V) { bHelp = !bHelp; }
void AExoPlayerController::OnEscape(const FInputActionValue& V)
{
	if (bHangar || bMap) { bHangar = false; bMap = false; ApplyUiMode(); }
	else bHelp = false;
}

void AExoPlayerController::OnZoom(const FInputActionValue& V)
{
	const float D = V.Get<float>();
	if (bMap) { MapZoom = FMath::Clamp(MapZoom * (D > 0.f ? 1.25f : 0.8f), 0.25f, 16.f); return; }
	if (AExoShip* S = GetShip()) S->InputZoom(D);
}
