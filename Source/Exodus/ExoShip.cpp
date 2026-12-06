#include "ExoShip.h"
#include "Exodus.h"
#include "ExoData.h"
#include "ExoMovement.h"
#include "ExoUniverse.h"
#include "ExoVisuals.h"
#include "ExoProjectile.h"
#include "ExoLoot.h"
#include "ExoNPC.h"
#include "ExoGameMode.h"
#include "ExoPlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/DamageEvents.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"

AExoShip::AExoShip(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UExoMovement>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	GetCapsuleComponent()->InitCapsuleSize(240.f, 240.f);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// Attached to the (empty) character mesh so remote ships get the engine's network smoothing.
	GetMesh()->SetRelativeLocation(FVector::ZeroVector);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(GetMesh());
	VisualRoot->SetUsingAbsoluteRotation(true);

	Boom = CreateDefaultSubobject<USpringArmComponent>(TEXT("Boom"));
	Boom->SetupAttachment(GetCapsuleComponent());
	Boom->TargetArmLength = 1500.f;
	Boom->SocketOffset = FVector(0.f, 0.f, 320.f);
	Boom->bUsePawnControlRotation = true;
	Boom->bInheritRoll = false;
	Boom->bDoCollisionTest = false;
	Boom->bEnableCameraLag = true;
	Boom->CameraLagSpeed = 14.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Boom, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(95.f);

	Comp.Init(0, ExoNumSlots);
	Stats = ExoData::ComputeStats(Comp, Level);
}

void AExoShip::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AExoShip, Comp);
	DOREPLIFETIME(AExoShip, Level);
	DOREPLIFETIME(AExoShip, ShipClass);
	DOREPLIFETIME(AExoShip, Hull);
	DOREPLIFETIME(AExoShip, Shield);
	DOREPLIFETIME(AExoShip, Fuel);
	DOREPLIFETIME(AExoShip, bDead);
	DOREPLIFETIME(AExoShip, bCharging);
	DOREPLIFETIME(AExoShip, bRecalling);
	DOREPLIFETIME(AExoShip, PilotName);
	DOREPLIFETIME_CONDITION(AExoShip, Cargo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, Vault, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, Xp, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, Kills, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, NpcKills, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, Deaths, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, MaxTier, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, bDocked, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, Warnings, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, Harvest, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, MissileReadyAt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, RecallReadyAt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, JumpReadyAt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, ChargeEndAt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, RecallEndAt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, RespawnAt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AExoShip, LastHitAt, COND_OwnerOnly);
}

void AExoShip::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	RecalcStats();
	RebuildVisual();
}

// ----------------------------------------------------------------------------- helpers

UExoMovement* AExoShip::GetExoMovement() const { return Cast<UExoMovement>(GetCharacterMovement()); }

float AExoShip::Now() const
{
	const UWorld* W = GetWorld();
	if (!W) return 0.f;
	if (const AGameStateBase* GS = W->GetGameState()) return (float)GS->GetServerWorldTimeSeconds();
	return W->GetTimeSeconds();
}

bool AExoShip::IsInSafeZone() const { return ExoData::ZoneAt(GetActorLocation()).bSafe; }
int32 AExoShip::GetTier() const { return ExoData::ZoneAt(GetActorLocation()).Tier; }
FRotator AExoShip::GetAimRotation() const { return GetBaseAimRotation(); }

void AExoShip::Fx(int32 Kind, float Size, const FLinearColor& Color) const
{
	if (AExoUniverse* U = AExoUniverse::Get(this)) U->MulticastFx(GetActorLocation(), Size, Color, (EExoFx)Kind);
}

void AExoShip::Notify(const FString& Text, const FLinearColor& Color)
{
	if (AExoPlayerController* PC = Cast<AExoPlayerController>(GetController())) PC->ClientFeed(Text, Color);
}

void AExoShip::RecalcStats()
{
	if (Comp.Num() != ExoNumSlots) Comp.SetNumZeroed(ExoNumSlots);
	Stats = ExoData::ComputeStats(Comp, Level);
	ShipClass = ExoData::ShipClass(Comp);
	if (UCharacterMovementComponent* M = GetCharacterMovement())
	{
		M->MaxFlySpeed = Stats.MaxSpeed;
		M->MaxAcceleration = Stats.Accel;
		M->BrakingDecelerationFlying = Stats.Braking;
	}
	if (HasAuthority())
	{
		Hull = FMath::Min(Hull, Stats.MaxHull);
		Shield = FMath::Min(Shield, Stats.MaxShield);
		Fuel = FMath::Min(Fuel, Stats.FuelCap);
	}
}

void AExoShip::OnRep_Comp()
{
	RecalcStats();
	RebuildVisual();
}

void AExoShip::OnRep_Dead()
{
	VisualRoot->SetVisibility(!bDead, true);
	SetActorEnableCollision(!bDead);
	if (!bDead) GetCharacterMovement()->SetMovementMode(MOVE_Flying);
}

void AExoShip::GainXp(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0) return;
	Xp += Amount;
	bool bUp = false;
	while (Xp >= ExoData::XpForLevel(Level)) { Xp -= ExoData::XpForLevel(Level); Level++; bUp = true; }
	if (bUp)
	{
		RecalcStats();
		Notify(FString::Printf(TEXT("Pilot level %d! (+2%% hull & damage)"), Level), FLinearColor(1.f, 0.88f, 0.4f));
		Fx((int32)EExoFx::LevelUp, 600.f, FLinearColor(1.f, 0.88f, 0.4f));
	}
}

bool AExoShip::CanTakeLoot(const FExoInventory& Items) const
{
	if (bDead) return false;
	if (Cargo.Total() < Stats.Cargo) return true;
	return Items.Get(EExoRes::Fuel) > 0 && Fuel < Stats.FuelCap - 4.f;
}

int32 AExoShip::GiveItems(FExoInventory& Items)
{
	if (!HasAuthority()) return 0;
	Items.Fix();
	Cargo.Fix();
	AExoPlayerController* PC = Cast<AExoPlayerController>(GetController());
	int32 Taken = 0;

	// Fuel ice tops up the tank first (1 unit = 5 fuel).
	const int32 FuelUnits = Items.Get(EExoRes::Fuel);
	if (FuelUnits > 0 && Fuel < Stats.FuelCap)
	{
		const int32 Use = FMath::Min(FuelUnits, FMath::CeilToInt((Stats.FuelCap - Fuel) / 5.f));
		Fuel = FMath::Min(Stats.FuelCap, Fuel + Use * 5.f);
		Items.Add(EExoRes::Fuel, -Use);
		if (PC) PC->ClientPickup(EExoRes::Fuel, Use);
	}
	int32 Free = Stats.Cargo - Cargo.Total();
	for (int32 i = 0; i < ExoNumRes && Free > 0; i++)
	{
		const int32 N = FMath::Min(Items.Counts[i], Free);
		if (N <= 0) continue;
		Cargo.Add((EExoRes)i, N);
		Items.Add((EExoRes)i, -N);
		Free -= N;
		Taken += N;
		if (PC) PC->ClientPickup((EExoRes)i, N);
	}
	if (!Items.IsEmpty() && Now() - FullMsgAt > 4.f)
	{
		FullMsgAt = Now();
		Notify(TEXT("Cargo full! Fly back to the Ark (or press R to recall) to bank it."), FLinearColor(1.f, 0.72f, 0.42f));
	}
	return Taken;
}

void AExoShip::LoadProfile(const FExoProfile& P)
{
	Comp = P.Comp;
	Comp.SetNumZeroed(ExoNumSlots);
	for (int32 i = 0; i < ExoNumSlots; i++) Comp[i] = (uint8)FMath::Clamp((int32)Comp[i], 0, ExoData::SlotMax((EExoSlot)i));
	Vault = P.Vault; Vault.Fix();
	Cargo = P.Cargo; Cargo.Fix();
	Xp = P.Xp; Level = FMath::Max(1, P.Level);
	Kills = P.Kills; NpcKills = P.NpcKills; Deaths = P.Deaths; MaxTier = P.MaxTier; Found = P.Found;
	RecalcStats();
	Hull = Stats.MaxHull; Shield = Stats.MaxShield; Fuel = Stats.FuelCap;
	RebuildVisual();
}

FExoProfile AExoShip::MakeProfile() const
{
	FExoProfile P;
	P.Comp = Comp; P.Vault = Vault; P.Cargo = Cargo; P.Xp = Xp; P.Level = Level;
	P.Kills = Kills; P.NpcKills = NpcKills; P.Deaths = Deaths; P.MaxTier = MaxTier; P.Found = Found;
	return P;
}

bool AExoShip::CanDash() const { return !bDead && Fuel >= 5.f && !bCharging; }

void AExoShip::OnDashed()
{
	Fuel = FMath::Max(0.f, Fuel - 5.f);
	IFrameUntil = Now() + 0.3f;
}

FVector AExoShip::GetGravityDrift(const FVector& Location) const
{
	AExoUniverse* U = AExoUniverse::Get(this);
	if (!U || bDead) return FVector::ZeroVector;
	FVector Drift = FVector::ZeroVector;
	U->ForEachBodyNear(Location, [&Drift, &Location](const FExoBodyData& B)
	{
		const FVector Delta = B.Location - Location;
		const float D = FMath::Max(1.f, (float)Delta.Size());
		const FVector Dir = Delta / D;
		if (B.Type == EExoBody::BlackHole)
		{
			if (D < B.Pull) Drift += Dir * FMath::Min(15000.f, 2.24e7f / D);
		}
		else
		{
			const float Reach = B.Radius * 2.2f;
			if (D < Reach) Drift += Dir * 400.f * (1.f - (D - B.Radius) / (Reach - B.Radius));
		}
	});
	return Drift;
}

// ----------------------------------------------------------------------------- input

void AExoShip::InputFire(bool bOn) { bWantsFire = bOn; ServerSetFiring(bOn); }
void AExoShip::InputMissiles(bool bOn) { bWantsMissiles = bOn; ServerSetMissiles(bOn); }
void AExoShip::InputHarvest(bool bOn) { bWantsHarvest = bOn; ServerSetHarvest(bOn); }
void AExoShip::InputBoost(bool bOn) { if (UExoMovement* M = GetExoMovement()) M->bWantsBoost = bOn; }
void AExoShip::InputDash() { if (UExoMovement* M = GetExoMovement()) M->bWantsDash = true; }
void AExoShip::InputRecall() { ServerRecall(); }
void AExoShip::InputHyperjump() { ServerHyperjump(); }
void AExoShip::InputCraft(EExoSlot Slot) { ServerCraft(Slot); }
void AExoShip::InputZoom(float Delta) { TargetArmLength = FMath::Clamp(TargetArmLength - Delta * 150.f, 700.f, 4000.f); }

void AExoShip::ServerSetFiring_Implementation(bool bOn) { bWantsFire = bOn; }
void AExoShip::ServerSetMissiles_Implementation(bool bOn) { bWantsMissiles = bOn; }
void AExoShip::ServerSetHarvest_Implementation(bool bOn) { bWantsHarvest = bOn; }

void AExoShip::ServerRecall_Implementation()
{
	if (bDead) return;
	const float T = Now();
	if (bRecalling) { bRecalling = false; Notify(TEXT("Recall cancelled."), FLinearColor(1.f, 0.72f, 0.42f)); }
	else if (FVector::Dist2D(GetActorLocation(), FVector::ZeroVector) < 12000.f) Notify(TEXT("Already near the Ark."), FLinearColor(1.f, 0.72f, 0.42f));
	else if (T < RecallReadyAt) Notify(FString::Printf(TEXT("Recall recharging (%ds)."), FMath::CeilToInt(RecallReadyAt - T)), FLinearColor(1.f, 0.72f, 0.42f));
	else if (T - LastHitAt < 6.f) Notify(TEXT("Can't recall while in combat."), FLinearColor(1.f, 0.48f, 0.48f));
	else { bRecalling = true; RecallEndAt = T + 4.f; Notify(TEXT("Recalling to the Ark... taking damage cancels it.")); }
}

void AExoShip::ServerHyperjump_Implementation()
{
	if (bDead) return;
	const float T = Now();
	if (Stats.Hyper <= 0) Notify(TEXT("No hyperdrive installed. Build one in the hangar (needs Tier II materials)."), FLinearColor(1.f, 0.72f, 0.42f));
	else if (bCharging) { bCharging = false; Notify(TEXT("Jump aborted."), FLinearColor(1.f, 0.72f, 0.42f)); }
	else if (T < JumpReadyAt) Notify(FString::Printf(TEXT("Hyperdrive cooling (%ds)."), FMath::CeilToInt(JumpReadyAt - T)), FLinearColor(1.f, 0.72f, 0.42f));
	else if (Fuel < Stats.HyperFuel) Notify(FString::Printf(TEXT("Not enough fuel to jump (%d needed)."), (int32)Stats.HyperFuel), FLinearColor(1.f, 0.48f, 0.48f));
	else { bCharging = true; ChargeEndAt = T + 2.5f; Notify(TEXT("Hyperdrive charging - aim where you want to go."), FLinearColor(0.75f, 0.55f, 1.f)); }
}

void AExoShip::ServerCraft_Implementation(EExoSlot Slot)
{
	if (bDead || (int32)Slot >= ExoNumSlots) return;
	if (!bDocked) { Notify(TEXT("Dock at the Ark to install upgrades."), FLinearColor(1.f, 0.72f, 0.42f)); return; }
	const int32 L = Comp[(int32)Slot] + 1;
	const FExoSlotInfo& Info = ExoData::Slot(Slot);
	if (L > Info.Max) { Notify(FString::Printf(TEXT("%s is fully upgraded."), Info.Name), FLinearColor(1.f, 0.72f, 0.42f)); return; }
	const auto Cost = ExoData::UpgradeCost(Slot, L);
	for (const auto& C : Cost)
	{
		if (Vault.Get(C.Key) < C.Value)
		{
			Notify(FString::Printf(TEXT("Need %d more %s."), C.Value - Vault.Get(C.Key), ExoData::Res(C.Key).Name), FLinearColor(1.f, 0.48f, 0.48f));
			return;
		}
	}
	for (const auto& C : Cost) Vault.Add(C.Key, -C.Value);
	Comp[(int32)Slot] = (uint8)L;
	RecalcStats();
	Hull = Stats.MaxHull; Shield = Stats.MaxShield; Fuel = Stats.FuelCap;
	RebuildVisual();
	GainXp(40 * L);
	Fx((int32)EExoFx::LevelUp, 700.f, FLinearColor(0.49f, 1.f, 0.61f));
	Notify(FString::Printf(TEXT("%s upgraded to %s."), Info.Name, *ExoData::MarkName(L)), FLinearColor(0.49f, 1.f, 0.61f));
}

// ----------------------------------------------------------------------------- combat

void AExoShip::SpawnShots(const FVector& Origin, const FVector& Dir, int32 Count, EExoShot Kind, AActor* Homing, bool bAuthoritative, int32 WeaponLevel)
{
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
	const bool bMissile = Kind == EExoShot::Missile;
	for (int32 i = 0; i < Count; i++)
	{
		const float Off = (i - (Count - 1) * 0.5f);
		FVector D = Dir;
		FVector O = Origin + Right * Off * (bMissile ? 120.f : 70.f);
		if (bMissile) D = (Dir + Right * Off * 0.35f).GetSafeNormal();
		const float Speed = bMissile ? 7000.f : Stats.BoltSpeed;
		const FVector Vel = D * Speed + GetVelocity() * 0.3f;
		const float Damage = bMissile ? Stats.MissileDamage : Stats.Damage;
		AExoProjectile::Fire(GetWorld(), this, O, Vel, Kind, Damage, bMissile ? 2.f : Stats.MineMult, Homing, bAuthoritative, WeaponLevel);
	}
}

void AExoShip::FireGuns(bool bAuthoritative)
{
	const FVector Dir = GetAimRotation().Vector();
	const FVector Origin = GetActorLocation() + Dir * 420.f;
	SpawnShots(Origin, Dir, Stats.Guns, EExoShot::Bolt, nullptr, bAuthoritative, Comp[(int32)EExoSlot::Weapons]);
	if (bAuthoritative) MulticastShot(Origin, Dir, (uint8)Stats.Guns, EExoShot::Bolt, nullptr, Comp[(int32)EExoSlot::Weapons]);
}

AActor* AExoShip::FindMissileTarget() const
{
	const FVector Eye = GetActorLocation();
	const FVector Aim = GetAimRotation().Vector();
	AActor* Best = nullptr;
	float BestDot = FMath::Cos(FMath::DegreesToRadians(25.f));
	auto Consider = [&](AActor* A)
	{
		const FVector To = A->GetActorLocation() - Eye;
		const float Dist = To.Size();
		if (Dist > 30000.f || Dist < 1.f) return;
		const float Dot = FVector::DotProduct(To / Dist, Aim);
		if (Dot > BestDot) { BestDot = Dot; Best = A; }
	};
	for (TActorIterator<AExoNPC> It(GetWorld()); It; ++It) Consider(*It);
	for (TActorIterator<AExoShip> It(GetWorld()); It; ++It)
		if (*It != this && !It->IsDead() && !It->IsInSafeZone() && !IsInSafeZone()) Consider(*It);
	return Best;
}

void AExoShip::FireMissiles()
{
	MissileReadyAt = Now() + Stats.MissileCooldown;
	AActor* Target = FindMissileTarget();
	const FVector Dir = GetAimRotation().Vector();
	const FVector Origin = GetActorLocation() + Dir * 200.f - FVector(0, 0, 80.f);
	SpawnShots(Origin, Dir, Stats.MissileCount, EExoShot::Missile, Target, true, 0);
	MulticastShot(Origin, Dir, (uint8)Stats.MissileCount, EExoShot::Missile, Target, 0);
}

void AExoShip::MulticastShot_Implementation(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Dir, uint8 Count, EExoShot Kind, AActor* Homing, uint8 WeaponLevel)
{
	if (HasAuthority()) return;                                   // server already has the real projectiles
	if (IsLocallyControlled() && Kind == EExoShot::Bolt) return;   // owner already spawned predicted bolts
	SpawnShots(Origin, Dir, Count, Kind, Homing, false, WeaponLevel);
}

float AExoShip::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bDead || DamageAmount <= 0.f) return 0.f;
	const float T = Now();
	if (T < IFrameUntil) return 0.f;
	if (AExoShip* Other = Cast<AExoShip>(DamageCauser))
	{
		if (Other == this || IsInSafeZone() || Other->IsInSafeZone()) return 0.f; // PvP only outside the safe zone
	}
	else if (IsInSafeZone()) return 0.f;

	float Amount = DamageAmount * (1.f - Stats.Armor);
	LastHitAt = T;
	if (bRecalling) { bRecalling = false; Notify(TEXT("Recall interrupted!"), FLinearColor(1.f, 0.48f, 0.48f)); }
	const float Absorb = FMath::Min(Shield, Amount);
	Shield -= Absorb;
	Amount -= Absorb;
	Hull -= Amount;
	if (Hull <= 0.f) Die(DamageCauser, FString());
	return DamageAmount;
}

void AExoShip::EnvDamage(float Amount, const FString& Cause)
{
	if (bDead || Amount <= 0.f) return;
	Hull -= Amount; // environment ignores shields
	if (Hull <= 0.f) Die(nullptr, Cause);
}

void AExoShip::Die(AActor* Killer, const FString& Cause)
{
	if (bDead) return;
	bDead = true;
	Hull = 0.f;
	Deaths++;
	bRecalling = false;
	bCharging = false;
	RespawnAt = Now() + 4.f;
	Fx((int32)EExoFx::Explosion, 900.f, FLinearColor(1.f, 0.6f, 0.25f));
	if (!Cargo.IsEmpty())
	{
		AExoLoot::SpawnLoot(GetWorld(), GetActorLocation(), Cargo, EExoLootKind::Crate, 150.f, FVector::ZeroVector);
		Cargo.Clear();
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

	const FLinearColor Red(1.f, 0.54f, 0.54f);
	if (AExoShip* K = Cast<AExoShip>(Killer))
	{
		K->Kills++;
		K->GainXp(60 + Level * 15);
		AExoGameMode::Broadcast(this, FString::Printf(TEXT("%s destroyed %s in combat!"), *K->PilotName, *PilotName), Red);
	}
	else if (AExoNPC* N = Cast<AExoNPC>(Killer))
	{
		AExoGameMode::Broadcast(this, FString::Printf(TEXT("%s was destroyed by a %s."), *PilotName, N->Info().Name), Red);
	}
	else
	{
		AExoGameMode::Broadcast(this, FString::Printf(TEXT("%s %s."), *PilotName, Cause.IsEmpty() ? TEXT("was destroyed") : *Cause), Red);
	}
	Notify(TEXT("Ship destroyed - cargo lost, upgrades kept. Respawning at the Ark..."), FLinearColor(1.f, 0.72f, 0.42f));
	OnRep_Dead();
}

void AExoShip::Respawn()
{
	bDead = false;
	Hull = Stats.MaxHull; Shield = Stats.MaxShield; Fuel = Stats.FuelCap;
	IFrameUntil = Now() + 2.f;
	OnRep_Dead();
	TeleportToArk();
}

void AExoShip::TeleportToArk()
{
	const float A = FMath::FRand() * 2.f * PI;
	const FVector P(FMath::Cos(A) * 4200.f, FMath::Sin(A) * 4200.f, 0.f);
	GetCharacterMovement()->StopMovementImmediately();
	TeleportTo(P, FRotator(0.f, FMath::RadiansToDegrees(A), 0.f), false, true);
	Fx((int32)EExoFx::Warp, 800.f, FLinearColor(0.75f, 0.55f, 1.f));
}

void AExoShip::Discover(const FExoBodyData& Body)
{
	if (Found.Contains(Body.Id)) return;
	Found.Add(Body.Id);
	GainXp(5000);
	AExoUniverse* U = AExoUniverse::Get(this);
	const FLinearColor Green(0.36f, 1.f, 0.6f);
	if (U && U->RegisterDiscovery(Body, PilotName))
	{
		AExoGameMode::Broadcast(this, FString::Printf(TEXT("*** %s DISCOVERED A HABITABLE WORLD: %s! Humanity has a new home. ***"), *PilotName, *Body.Name), Green);
		AExoGameMode::SaveNow(this);
	}
	else
	{
		AExoGameMode::Broadcast(this, FString::Printf(TEXT("%s reached the habitable world %s."), *PilotName, *Body.Name), Green);
	}
}

// ----------------------------------------------------------------------------- tick

void AExoShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority()) ServerTickShip(DeltaSeconds);

	// Owning client: predict our own bolts so firing feels instant (server spawns the real ones).
	if (IsLocallyControlled() && !HasAuthority() && bWantsFire && !bDead && !bCharging && !bRecalling)
	{
		const float T = GetWorld()->GetTimeSeconds();
		if (T >= LocalNextFireAt) { LocalNextFireAt = T + 1.f / Stats.FireRate; FireGuns(false); }
	}
	if (Boom) Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, TargetArmLength, DeltaSeconds, 6.f);
	UpdateVisual(DeltaSeconds);
}

void AExoShip::ServerTickShip(float DeltaSeconds)
{
	const float T = Now();
	if (bDead) { if (T >= RespawnAt) Respawn(); return; }

	const FExoZone& Zone = ExoData::ZoneAt(GetActorLocation());
	if (Zone.Tier > MaxTier)
	{
		MaxTier = Zone.Tier;
		GainXp(150 * Zone.Tier);
		Notify(FString::Printf(TEXT("New region discovered: %s (%s)"), Zone.Name, Zone.Sub));
	}

	ApplyEnvironment(DeltaSeconds);
	if (bDead) return;

	UExoMovement* M = GetExoMovement();
	if (M && M->bWantsBoost && GetVelocity().SizeSquared() > 10000.f && Fuel > 0.f) Fuel = FMath::Max(0.f, Fuel - 8.f * DeltaSeconds);

	if (bWantsFire && T >= NextFireAt && !bCharging && !bRecalling) { NextFireAt = T + 1.f / Stats.FireRate; FireGuns(true); }
	if (bWantsMissiles && Stats.MissileCount > 0 && T >= MissileReadyAt && !bCharging) FireMissiles();

	if (T - LastHitAt > Stats.ShieldDelay) Shield = FMath::Min(Stats.MaxShield, Shield + Stats.ShieldRegen * DeltaSeconds);
	if (Zone.bSafe) Fuel = FMath::Min(Stats.FuelCap, Fuel + 3.f * DeltaSeconds);

	// Docking at the Ark: repair, refuel, bank cargo.
	bDocked = FVector::Dist(GetActorLocation(), FVector::ZeroVector) < ExoData::ArkDockRadius;
	if (bDocked)
	{
		Hull = Stats.MaxHull; Shield = Stats.MaxShield; Fuel = Stats.FuelCap;
		const int32 Total = Cargo.Total();
		if (Total > 0)
		{
			Vault.AddAll(Cargo);
			Cargo.Clear();
			Notify(FString::Printf(TEXT("Banked %d units in the Ark vault. Banked resources are never lost."), Total), FLinearColor(0.49f, 1.f, 0.61f));
		}
		if (!bWasDocked) Notify(TEXT("Docked at the Ark - repaired & refueled. Press TAB for the hangar."));
	}
	bWasDocked = bDocked;

	if (bRecalling && T >= RecallEndAt)
	{
		bRecalling = false;
		RecallReadyAt = T + 45.f;
		Fx((int32)EExoFx::Warp, 800.f, FLinearColor(0.56f, 0.89f, 1.f));
		TeleportToArk();
	}

	if (bCharging && T >= ChargeEndAt)
	{
		bCharging = false;
		const FVector Dir = GetAimRotation().Vector();
		Fx((int32)EExoFx::Warp, 1200.f, FLinearColor(0.75f, 0.55f, 1.f));
		const FVector Dest = GetActorLocation() + Dir * Stats.HyperRange;
		if (!TeleportTo(Dest, GetActorRotation(), false, false)) TeleportTo(Dest + FVector(0, 0, 5000.f), GetActorRotation(), false, true);
		GetCharacterMovement()->Velocity = Dir * Stats.MaxSpeed;
		Fuel -= Stats.HyperFuel;
		JumpReadyAt = T + Stats.HyperCooldown;
		Fx((int32)EExoFx::Warp, 1200.f, FLinearColor(0.75f, 0.55f, 1.f));
	}

	UpdateHarvest(DeltaSeconds);
}

void AExoShip::ApplyEnvironment(float DeltaSeconds)
{
	Warnings.Reset();
	const FVector P = GetActorLocation();
	const FExoZone& Zone = ExoData::ZoneAt(P);
	const int32 Hz = Stats.Hazard;
	if (Zone.Radiation > Hz)
	{
		Warnings.Add(FString::Printf(TEXT("RADIATION %d > PLATING %d"), Zone.Radiation, Hz));
		EnvDamage((Zone.Radiation - Hz) * (2 + Zone.Tier) * DeltaSeconds, TEXT("was cooked by cosmic radiation"));
	}
	AExoUniverse* U = AExoUniverse::Get(this);
	if (!U) return;
	TArray<FExoBodyData> Habitable;
	U->ForEachBodyNear(P, [&](const FExoBodyData& B)
	{
		if (bDead) return;
		const float D = (float)FVector::Dist(P, B.Location);
		if (B.Type == EExoBody::BlackHole)
		{
			if (D < B.Pull) Warnings.AddUnique(TEXT("GRAVITY WELL"));
			if (D < B.Radius * 0.7f) Die(nullptr, TEXT("was consumed by a black hole"));
		}
		else if (B.Type == EExoBody::Star)
		{
			if (D < B.Radius * 3.f && Hz < B.Heat)
			{
				Warnings.Add(FString::Printf(TEXT("STELLAR HEAT %d > PLATING %d"), B.Heat, Hz));
				EnvDamage((B.Heat - Hz + 1) * 10.f * FMath::Max(0.f, 1.f - (D - B.Radius) / (2.f * B.Radius)) * DeltaSeconds, TEXT("burned up near a star"));
			}
			if (D < B.Radius + 400.f) EnvDamage(120.f * DeltaSeconds, TEXT("flew into a star"));
		}
		else if (B.bHabitable && D < B.Radius * 2.2f) Habitable.Add(B);
	});
	for (const FExoBodyData& B : Habitable) Discover(B);
}

void AExoShip::UpdateHarvest(float DeltaSeconds)
{
	AExoUniverse* U = AExoUniverse::Get(this);
	FExoHarvestInfo Info;
	if (!U) { Harvest = Info; return; }
	const FVector P = GetActorLocation();
	bool bHave = false;
	FExoBodyData Target;
	U->ForEachBodyNear(P, [&](const FExoBodyData& B)
	{
		const float D = (float)FVector::Dist(P, B.Location);
		const bool bIn = (B.Type == EExoBody::Planet && D < B.Radius + 3000.f) ||
			(B.Type == EExoBody::Star && D > B.Radius && D < B.Radius * 2.6f) ||
			(B.Type == EExoBody::BlackHole && D > B.Radius * 1.5f && D < B.Radius * 7.f);
		if (bIn) { Target = B; bHave = true; }
	});
	if (!bHave) { HarvestAccum = 0.f; Harvest = Info; return; }

	Info.bValid = true;
	Info.bActive = bWantsHarvest;
	Info.Name = Target.Name;
	Info.ResA = (uint8)Target.ResA;
	Info.ResB = (uint8)Target.ResB;
	Info.Stock = U->GetBodyStock(Target);
	Harvest = Info;
	if (!bWantsHarvest) { HarvestAccum = 0.f; return; }

	HarvestAccum += DeltaSeconds;
	if (HarvestAccum < 0.6f) return;
	HarvestAccum = 0.f;
	if (Info.Stock < 1)
	{
		if (FMath::FRand() < 0.2f) Notify(TEXT("Deposits depleted - they regrow over time."), FLinearColor(1.f, 0.72f, 0.42f));
		return;
	}
	const EExoRes Res = FMath::FRand() < 0.65f ? Target.ResA : Target.ResB;
	const int32 Want = FMath::Max(1, FMath::RoundToInt((1.f + FMath::FRand() * 2.f) * Stats.YieldMult));
	FExoInventory Items;
	Items.Add(Res, FMath::Min(Want, Info.Stock));
	const int32 Before = Items.Total();
	GiveItems(Items);
	const int32 Got = Before - Items.Total();
	if (Got > 0)
	{
		U->TakeBodyStock(Target, Got);
		GainXp(Got * (1 + ExoData::Res(Res).Tier));
		U->MulticastFx(P + (Target.Location - P).GetSafeNormal() * 600.f, 120.f, ExoData::Res(Res).Color, EExoFx::Hit);
	}
}

// ----------------------------------------------------------------------------- visuals

void AExoShip::RebuildVisual()
{
	if (!VisualRoot || GetNetMode() == NM_DedicatedServer) return;
	int32 Key = Level * 1000003;
	for (int32 i = 0; i < Comp.Num(); i++) Key = Key * 31 + Comp[i];
	if (Key == BuiltVisualKey) return;
	BuiltVisualKey = Key;
	ExoVis::DestroyParts(Parts);
	Flames.Reset();

	auto C = [this](EExoSlot S) { return Comp.IsValidIndex((int32)S) ? (int32)Comp[(int32)S] : 0; };
	const int32 H = C(EExoSlot::Hull), A = C(EExoSlot::Aero), Th = C(EExoSlot::Thrusters), W = C(EExoSlot::Weapons);
	const int32 Cls = ShipClass;
	const FLinearColor Accent = ExoData::ClassColor(Cls);
	const FLinearColor Body = FMath::Lerp(FLinearColor(0.3f, 0.33f, 0.37f), FLinearColor(0.85f, 0.9f, 1.f), FMath::Min(1.f, Cls / 30.f));
	const FLinearColor Dark(0.05f, 0.06f, 0.08f);
	const FLinearColor Flame = Th < 2 ? FLinearColor(1.f, 0.55f, 0.15f) : Th < 4 ? FLinearColor(0.25f, 0.75f, 1.f) : FLinearColor(0.75f, 0.35f, 1.f);
	auto Add = [this](EExoShape S, FVector L, FRotator R, FVector Sc, FLinearColor Col, bool bGlow = false)
	{
		UStaticMeshComponent* P = ExoVis::AddPart(this, VisualRoot, S, L, R, Sc, Col, bGlow);
		Parts.Add(P);
		return P;
	};
	const FRotator AlongX(-90.f, 0.f, 0.f);

	// Hull + nose
	const float Len = 3.f + 0.25f * H, Wid = 1.f + 0.12f * H, Hgt = 0.55f + 0.05f * H;
	const float HalfLen = 50.f * Len, HalfWid = 50.f * Wid;
	Add(EExoShape::Cube, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Len, Wid, Hgt), Body);
	const float NoseL = 1.2f + 0.15f * H;
	Add(EExoShape::Cone, FVector(HalfLen + 50.f * NoseL, 0, 0), AlongX, FVector(Hgt * 1.6f, Wid * 0.95f, NoseL), Body);
	Add(EExoShape::Sphere, FVector(HalfLen * 0.35f, 0, 50.f * Hgt + 5.f), FRotator::ZeroRotator, FVector(1.1f, 0.7f, 0.45f), FLinearColor(0.45f, 0.85f, 1.f), true);
	Add(EExoShape::Cube, FVector(-HalfLen * 0.2f, 0, 50.f * Hgt + 2.f), FRotator::ZeroRotator, FVector(Len * 0.6f, 0.12f, 0.05f), Accent, true);

	// Defensive plating
	for (int32 i = 0; i < FMath::Min(H, 4); i++)
		for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const FVector Loc(-HalfLen * 0.6f + i * HalfLen * 0.4f, Side * (HalfWid + 8.f), 0);
			Add(EExoShape::Cube, Loc, FRotator::ZeroRotator, FVector(Len * 0.09f, 0.12f, Hgt * 1.1f), FMath::Lerp(Body, Dark, 0.4f));
			if (H >= 3) Add(EExoShape::Cube, Loc + FVector(0, Side * 7.f, 0), FRotator::ZeroRotator, FVector(Len * 0.07f, 0.03f, Hgt * 0.3f), Accent, true);
		}

	// Aero frame: wings, canards, tail fins
	const float Span = 180.f + 40.f * A + 15.f * H, Chord = 1.6f + 0.15f * A, Sweep = 15.f + 3.f * A;
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const FRotator WR(0.f, Side * Sweep, 0.f);
		const FVector Root(-HalfLen * 0.25f, Side * (HalfWid + Span * 0.5f), -5.f);
		Add(EExoShape::Cube, Root, WR, FVector(Chord, Span / 100.f, 0.12f), FMath::Lerp(Body, Dark, 0.25f));
		const FVector Tip = Root + WR.RotateVector(FVector(0, Side * Span * 0.5f, 0));
		Add(EExoShape::Sphere, Tip, FRotator::ZeroRotator, FVector(0.25f), A >= 2 ? Accent : FLinearColor(1.f, 0.2f, 0.2f), true);
		if (A >= 3) Add(EExoShape::Cube, FVector(HalfLen * 0.6f, Side * (HalfWid + 40.f + 6.f * A), 0), FRotator(0, Side * 25.f, 0), FVector(0.6f, 0.9f + 0.1f * A, 0.08f), Body);
		if (A >= 5) Add(EExoShape::Cube, FVector(-HalfLen * 0.8f, Side * 45.f, 70.f), FRotator(0, 0, Side * 20.f), FVector(0.9f, 0.08f, 0.9f), Accent, true);
		if (C(EExoSlot::Missiles) > 0)
		{
			const FVector Pod(-HalfLen * 0.1f, Side * (HalfWid + Span * 0.35f), -35.f);
			Add(EExoShape::Cube, Pod, FRotator::ZeroRotator, FVector(0.9f, 0.25f, 0.2f), Dark);
			Add(EExoShape::Sphere, Pod + FVector(50.f, 0, 0), FRotator::ZeroRotator, FVector(0.18f + 0.03f * C(EExoSlot::Missiles)), FLinearColor(1.f, 0.3f, 0.25f), true);
		}
	}

	// Thrusters
	const int32 NEng = 1 + (Th >= 2) + (Th >= 4);
	for (int32 i = 0; i < NEng; i++)
	{
		const float Y = (i - (NEng - 1) * 0.5f) * 75.f;
		const float R = 0.6f + 0.05f * Th;
		Add(EExoShape::Cylinder, FVector(-HalfLen - 30.f, Y, 0), AlongX, FVector(R, R, 0.9f), Dark);
		Flames.Add(Add(EExoShape::Sphere, FVector(-HalfLen - 95.f, Y, 0), FRotator::ZeroRotator, FVector(1.f, R * 0.75f, R * 0.75f), Flame, true));
	}

	// Weapons
	const int32 Guns = Stats.Guns;
	for (int32 i = 0; i < Guns; i++)
	{
		const float Y = (i - (Guns - 1) * 0.5f) * (90.f + 10.f * H);
		Add(EExoShape::Cylinder, FVector(HalfLen * 0.55f, Y, -50.f * Hgt - 8.f), AlongX, FVector(0.14f, 0.14f, 1.3f + 0.15f * W), W >= 4 ? Accent : FLinearColor(0.5f, 0.52f, 0.56f), W >= 4);
	}

	// Utility hardware
	if (const int32 Sh = C(EExoSlot::Shield))
		for (int32 i = 0; i < Sh; i++)
			Add(EExoShape::Sphere, FVector(-HalfLen * 0.5f + i * 45.f, (i % 2 ? 1 : -1) * (HalfWid + 4.f), 20.f), FRotator::ZeroRotator, FVector(0.16f), FLinearColor(0.35f, 0.7f, 1.f), true);
	if (const int32 Cg = C(EExoSlot::Cargo))
		for (int32 i = 0; i < FMath::Min(Cg, 3); i++)
			Add(EExoShape::Cube, FVector(-HalfLen * 0.75f + i * 60.f, 0, 50.f * Hgt + 20.f), FRotator::ZeroRotator, FVector(0.5f, 0.6f, 0.35f), FMath::Lerp(Body, Dark, 0.5f));
	if (const int32 Mi = C(EExoSlot::Mining))
		for (int32 Side = -1; Side <= 1; Side += 2)
			Add(EExoShape::Cylinder, FVector(HalfLen * 0.9f, Side * 30.f, -50.f * Hgt), AlongX, FVector(0.08f, 0.08f, 0.6f + 0.1f * Mi), FLinearColor(1.f, 0.6f, 0.2f), true);
	if (const int32 Sc = C(EExoSlot::Scanner))
	{
		Add(EExoShape::Cylinder, FVector(-HalfLen * 0.4f, 0, 50.f * Hgt + 40.f), FRotator::ZeroRotator, FVector(0.05f, 0.05f, 0.8f + 0.1f * Sc), Dark);
		Add(EExoShape::Sphere, FVector(-HalfLen * 0.4f, 0, 50.f * Hgt + 85.f + 5.f * Sc), FRotator::ZeroRotator, FVector(0.25f), Accent, true);
		if (Sc >= 6) Add(EExoShape::Cylinder, FVector(-HalfLen * 0.4f, 0, 50.f * Hgt + 60.f), FRotator::ZeroRotator, FVector(1.4f, 1.4f, 0.03f), FLinearColor(0.36f, 1.f, 0.6f), true);
	}
	if (const int32 Hy = C(EExoSlot::Hyperdrive))
	{
		const float RingR = 130.f + 15.f * Hy;
		for (int32 i = 0; i < 10; i++)
		{
			const float Ang = i / 10.f * 2.f * PI;
			Add(EExoShape::Sphere, FVector(-HalfLen - 20.f, FMath::Cos(Ang) * RingR, FMath::Sin(Ang) * RingR), FRotator::ZeroRotator, FVector(0.22f), FLinearColor(0.75f, 0.45f, 1.f), true);
		}
	}

	// Ships grow slightly as they become more advanced.
	VisualRoot->SetRelativeScale3D(FVector(1.f + FMath::Min(Cls, 65) * 0.006f));
	VisualRoot->SetVisibility(!bDead, true);
}

void AExoShip::UpdateVisual(float DeltaSeconds)
{
	if (!VisualRoot) return;
	const FRotator Aim = GetAimRotation();
	const FVector Vel = GetVelocity();
	const FVector Right = FRotationMatrix(Aim).GetUnitAxis(EAxis::Y);
	const float TargetRoll = FMath::Clamp((float)FVector::DotProduct(Vel, Right) / FMath::Max(1.f, Stats.MaxSpeed) * 35.f, -40.f, 40.f);
	BankRoll = FMath::FInterpTo(BankRoll, TargetRoll, DeltaSeconds, 5.f);
	VisualRoot->SetWorldRotation(FRotator(Aim.Pitch, Aim.Yaw, BankRoll));

	const float Thrust = FMath::Clamp((float)Vel.Size() / FMath::Max(1.f, Stats.MaxSpeed), 0.f, 1.8f);
	const float Flicker = 0.85f + 0.3f * FMath::FRand();
	for (UStaticMeshComponent* F : Flames)
	{
		if (!F) continue;
		FVector S = F->GetRelativeScale3D();
		S.X = (0.5f + Thrust * 1.6f) * Flicker;
		F->SetRelativeScale3D(S);
	}
}
