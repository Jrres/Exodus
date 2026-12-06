#include "ExoNPC.h"
#include "ExoShip.h"
#include "ExoLoot.h"
#include "ExoProjectile.h"
#include "ExoUniverse.h"
#include "ExoVisuals.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/CollisionProfile.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Runtime/Launch/Resources/Version.h"

AExoNPC::AExoNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5
	SetNetUpdateFrequency(30.f);
#else
	NetUpdateFrequency = 30.f;
#endif
	NetCullDistanceSquared = FMath::Square(90000.f);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(200.f);
	Collision->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
	SetRootComponent(Collision);

	VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
	VisualRoot->SetupAttachment(Collision);
	VisualRoot->SetUsingAbsoluteLocation(true);
	VisualRoot->SetUsingAbsoluteRotation(true);
}

void AExoNPC::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AExoNPC, Type, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AExoNPC, Tier, COND_InitialOnly);
	DOREPLIFETIME(AExoNPC, Hp);
	DOREPLIFETIME(AExoNPC, MaxHp);
}

AExoNPC* AExoNPC::SpawnNpc(UWorld* World, EExoNpc InType, const FVector& Location, int32 InTier)
{
	if (!World) return nullptr;
	const FTransform T(FRotator(0.f, FMath::FRand() * 360.f, 0.f), Location);
	AExoNPC* N = World->SpawnActorDeferred<AExoNPC>(AExoNPC::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!N) return nullptr;
	const FExoNpcInfo& I = ExoData::Npc(InType);
	const int32 Over = FMath::Max(0, InTier - I.BaseTier);
	N->Type = InType;
	N->Tier = InTier;
	N->MaxHp = I.Hp * (1.f + 0.6f * Over);
	N->Hp = N->MaxHp;
	N->Damage = I.Damage * (1.f + 0.35f * Over);
	N->Home = Location;
	N->Orbit = FMath::RandBool() ? 1.f : -1.f;
	N->FireCd = 1.f + FMath::FRand();
	N->FinishSpawning(T);
	return N;
}

void AExoNPC::BeginPlay()
{
	Super::BeginPlay();
	Collision->SetSphereRadius(Info().Radius);
	VisualRoot->SetWorldLocationAndRotation(GetActorLocation(), GetActorRotation());
	BuildVisual();
}

void AExoNPC::BuildVisual()
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const FExoNpcInfo& I = Info();
	const float R = I.Radius;
	const float S = R / 50.f;
	const FLinearColor Col = I.Color;
	const FLinearColor Dark(0.04f, 0.04f, 0.05f);
	auto Add = [this](EExoShape Shape, FVector L, FRotator Rot, FVector Sc, FLinearColor C, bool bGlow = false)
	{
		Parts.Add(ExoVis::AddPart(this, VisualRoot, Shape, L, Rot, Sc, C, bGlow));
	};
	const FRotator AlongX(-90.f, 0.f, 0.f);
	switch (Type)
	{
	case EExoNpc::Drone:
		Add(EExoShape::Cube, FVector::ZeroVector, FRotator(0, 45, 0), FVector(S * 0.7f, S * 0.7f, S * 0.3f), Dark);
		Add(EExoShape::Sphere, FVector(R * 0.2f, 0, 0), FRotator::ZeroRotator, FVector(S * 0.35f), Col, true);
		for (int32 i = 0; i < 4; i++) Add(EExoShape::Cylinder, FRotator(0, 45 + i * 90, 0).RotateVector(FVector(R * 0.8f, 0, 0)), FRotator::ZeroRotator, FVector(S * 0.3f, S * 0.3f, 0.05f), Col * 0.5f);
		break;
	case EExoNpc::Raider:
		Add(EExoShape::Cone, FVector(R * 0.3f, 0, 0), AlongX, FVector(S * 0.5f, S * 0.9f, S * 1.2f), Dark);
		for (int32 Side = -1; Side <= 1; Side += 2) Add(EExoShape::Cube, FVector(-R * 0.3f, Side * R * 0.6f, 0), FRotator(0, Side * -25, 0), FVector(S * 0.6f, S * 0.5f, 0.1f), Col);
		Add(EExoShape::Sphere, FVector(-R * 0.7f, 0, 0), FRotator::ZeroRotator, FVector(S * 0.25f), Col, true);
		break;
	case EExoNpc::Swarmer:
		Add(EExoShape::Sphere, FVector::ZeroVector, FRotator::ZeroRotator, FVector(S * 0.8f), FLinearColor(0.08f, 0.2f, 0.06f));
		for (int32 i = 0; i < 8; i++) Add(EExoShape::Cone, FRotator(i * 45 % 180 - 60, i * 45, 0).RotateVector(FVector(R * 0.7f, 0, 0)), FRotator(i * 45 % 180 - 60 - 90, i * 45, 0), FVector(S * 0.2f, S * 0.2f, S * 0.5f), Col, true);
		break;
	case EExoNpc::Hunter:
		Add(EExoShape::Sphere, FVector::ZeroVector, FRotator::ZeroRotator, FVector(S * 1.2f, S * 0.5f, S * 0.3f), Dark);
		for (int32 Side = -1; Side <= 1; Side += 2) Add(EExoShape::Cone, FVector(R * 0.2f, Side * R * 0.7f, 0), FRotator(-90, Side * 20, 0), FVector(S * 0.3f, S * 0.15f, S * 1.1f), Col, true);
		Add(EExoShape::Sphere, FVector(R * 0.5f, 0, 0), FRotator::ZeroRotator, FVector(S * 0.25f), FLinearColor::White, true);
		break;
	case EExoNpc::Warden:
		Add(EExoShape::Cylinder, FVector::ZeroVector, FRotator::ZeroRotator, FVector(S * 1.6f, S * 1.6f, S * 0.4f), Dark);
		Add(EExoShape::Cylinder, FVector::ZeroVector, FRotator::ZeroRotator, FVector(S * 1.75f, S * 1.75f, S * 0.08f), Col, true);
		Add(EExoShape::Sphere, FVector(0, 0, R * 0.3f), FRotator::ZeroRotator, FVector(S * 0.5f), Col, true);
		for (int32 i = 0; i < 3; i++) Add(EExoShape::Cylinder, FRotator(0, i * 120, 0).RotateVector(FVector(R * 0.7f, 0, 0)), AlongX, FVector(S * 0.15f, S * 0.15f, S * 0.8f), Col * 0.6f);
		break;
	case EExoNpc::Leviathan:
		for (int32 i = 0; i < 6; i++)
		{
			const float SegS = S * (1.f - i * 0.12f);
			Add(EExoShape::Sphere, FVector(-i * R * 0.6f, 0, FMath::Sin(i * 0.9f) * R * 0.2f), FRotator::ZeroRotator, FVector(SegS * 0.8f, SegS * 0.7f, SegS * 0.55f), i == 0 ? Dark : FLinearColor(0.15f, 0.02f, 0.04f));
			if (i > 0) Add(EExoShape::Cube, FVector(-i * R * 0.6f, 0, SegS * 30.f), FRotator(0, 0, 0), FVector(SegS * 0.2f, 0.08f, SegS * 0.4f), Col, true);
		}
		Add(EExoShape::Sphere, FVector(R * 0.35f, R * 0.25f, R * 0.1f), FRotator::ZeroRotator, FVector(S * 0.15f), Col, true);
		Add(EExoShape::Sphere, FVector(R * 0.35f, -R * 0.25f, R * 0.1f), FRotator::ZeroRotator, FVector(S * 0.15f), Col, true);
		break;
	case EExoNpc::Sentinel:
	default:
		Add(EExoShape::Cube, FVector::ZeroVector, FRotator::ZeroRotator, FVector(S * 0.9f), FLinearColor(0.12f, 0.1f, 0.05f));
		Add(EExoShape::Cylinder, FVector(R * 0.7f, 0, 0), AlongX, FVector(S * 0.18f, S * 0.18f, S * 0.9f), Col * 0.6f);
		Add(EExoShape::Sphere, FVector(R * 0.3f, 0, 0), FRotator::ZeroRotator, FVector(S * 0.45f), Col, true);
		break;
	}
}

float AExoNPC::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Hp <= 0.f) return 0.f;
	if (AExoShip* Ship = Cast<AExoShip>(DamageCauser))
	{
		LastDamager = Ship;
		if (!Target.IsValid()) Target = Ship;
	}
	Hp -= DamageAmount;
	if (Hp <= 0.f) Die();
	return DamageAmount;
}

void AExoNPC::Die()
{
	const FExoNpcInfo& I = Info();
	if (AExoUniverse* U = AExoUniverse::Get(this)) U->MulticastFx(GetActorLocation(), I.Radius * 2.5f, FLinearColor(1.f, 0.6f, 0.25f), EExoFx::Explosion);
	FRandomStream Rng(FMath::Rand());
	FExoInventory Items;
	ExoData::RollLoot(Rng, Tier, I.Loot, Items);
	AExoLoot::SpawnLoot(GetWorld(), GetActorLocation(), Items, EExoLootKind::Crate, 60.f, FVector::ZeroVector);
	if (AExoShip* K = LastDamager.Get())
	{
		K->NpcKills++;
		K->GainXp(FMath::RoundToInt(I.Xp * (1.f + 0.3f * Tier)));
	}
	Destroy();
}

void AExoNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority()) ServerThink(DeltaSeconds);

	// Smooth replicated movement on clients; servers snap.
	const float K = HasAuthority() ? 1.f : FMath::Min(1.f, DeltaSeconds * 12.f);
	VisualRoot->SetWorldLocation(FMath::Lerp(VisualRoot->GetComponentLocation(), GetActorLocation(), K));
	FRotator Rot = FMath::RInterpTo(VisualRoot->GetComponentRotation(), GetActorRotation(), DeltaSeconds, 8.f);
	if (Type == EExoNpc::Swarmer || Type == EExoNpc::Warden) { Spin += DeltaSeconds * 90.f; Rot.Roll = Spin; }
	VisualRoot->SetWorldRotation(Rot);
}

void AExoNPC::ServerThink(float DeltaSeconds)
{
	const FExoNpcInfo& I = Info();
	FireCd -= DeltaSeconds;
	const float Aggro = 20000.f + 2500.f * Tier;
	RetargetCd -= DeltaSeconds;
	if (RetargetCd <= 0.f)
	{
		RetargetCd = 0.7f;
		AExoShip* Best = nullptr;
		float BestD = Aggro;
		for (TActorIterator<AExoShip> It(GetWorld()); It; ++It)
		{
			if (It->IsDead() || It->IsInSafeZone()) continue;
			const float D = (float)FVector::Dist(It->GetActorLocation(), GetActorLocation());
			if (D < BestD) { BestD = D; Best = *It; }
		}
		if (Best) Target = Best;
		else if (Target.IsValid() && (Target->IsDead() || Target->IsInSafeZone())) Target = nullptr;
	}

	FVector Move = FVector::ZeroVector;
	AExoShip* T = Target.Get();
	if (T && !T->IsDead() && !T->IsInSafeZone())
	{
		const FVector To = T->GetActorLocation() - GetActorLocation();
		const float D = FMath::Max(1.f, (float)To.Size());
		const FVector Dir = To / D;
		if (D > Aggro * 1.6f) Target = nullptr;
		const float Want = I.bMelee ? 0.f : I.Range * 0.55f;
		const float Fwd = D > Want + 1200.f ? 1.f : D < Want - 1200.f ? -0.6f : 0.f;
		const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector).GetSafeNormal() * Orbit;
		Move = Dir * Fwd + Side * 0.7f;
		if (I.bMelee)
		{
			SetActorRotation(Dir.Rotation());
			if (D < I.Radius + 300.f && FireCd <= 0.f)
			{
				FireCd = 0.9f;
				if (AExoUniverse* U = AExoUniverse::Get(this)) U->MulticastFx(T->GetActorLocation(), 200.f, I.Color, EExoFx::Hit);
				T->TakeDamage(Damage, FDamageEvent(), nullptr, this);
				Velocity = -Dir * 4500.f;
			}
		}
		else
		{
			// Lead the target.
			const float Tt = D / FMath::Max(1.f, I.BoltSpeed);
			FVector Aim = (T->GetActorLocation() + T->GetVelocity() * Tt - GetActorLocation()).GetSafeNormal();
			Aim = (Aim + FMath::VRand() * 0.04f).GetSafeNormal();
			SetActorRotation(Aim.Rotation());
			if (D < I.Range && FireCd <= 0.f) Fire(Aim);
		}
	}
	else if (!I.bStatic)
	{
		const FVector ToHome = Home - GetActorLocation();
		if (ToHome.Size() > 3000.f) Move = ToHome.GetSafeNormal() * 0.4f;
		if (!Move.IsNearlyZero()) SetActorRotation(Move.Rotation());
	}
	else
	{
		SetActorRotation(GetActorRotation() + FRotator(0.f, 30.f * DeltaSeconds, 0.f));
	}

	// Enemies never enter the safe zone.
	const FVector P = GetActorLocation();
	const double R2D = FVector2D(P.X, P.Y).Size();
	if (R2D < ExoData::SafeRadius() + 4000.0 && R2D > 1.0) Move += FVector(P.X, P.Y, 0).GetSafeNormal() * 2.f;

	if (I.bStatic) return;
	Velocity += Move.GetClampedToMaxSize(1.f) * I.Speed * 2.2f * DeltaSeconds;
	Velocity *= FMath::Exp(-1.2f * DeltaSeconds);
	Velocity = Velocity.GetClampedToMaxSize(FMath::Max(I.Speed, (float)Velocity.Size() - 9000.f * DeltaSeconds));
	FHitResult Hit;
	AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);
	if (Hit.bBlockingHit)
	{
		Velocity = FVector::VectorPlaneProject(Velocity, Hit.ImpactNormal) + Hit.ImpactNormal * 300.f;
	}
}

void AExoNPC::Fire(const FVector& Dir)
{
	const FExoNpcInfo& I = Info();
	FireCd = 1.f / FMath::Max(0.1f, I.FireRate) * FMath::FRandRange(0.8f, 1.2f);
	const FVector Origin = GetActorLocation() + Dir * (I.Radius + 150.f);
	SpawnShots(Origin, Dir, I.Spread, EExoShot::EnemyBolt, nullptr, true);
	MulticastShot(Origin, Dir, (uint8)I.Spread, EExoShot::EnemyBolt, nullptr);
	if (I.bMissiles && (++Shots % 3) == 0 && Target.IsValid())
	{
		SpawnShots(Origin, Dir, 1, EExoShot::EnemyMissile, Target.Get(), true);
		MulticastShot(Origin, Dir, 1, EExoShot::EnemyMissile, Target.Get());
	}
}

void AExoNPC::SpawnShots(const FVector& Origin, const FVector& Dir, int32 Count, EExoShot Kind, AActor* Homing, bool bAuthoritative)
{
	const FExoNpcInfo& I = Info();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
	for (int32 i = 0; i < Count; i++)
	{
		const float Off = i - (Count - 1) * 0.5f;
		const FVector D = (Dir + Right * Off * 0.13f).GetSafeNormal();
		const float Speed = Kind == EExoShot::EnemyMissile ? 4500.f : I.BoltSpeed;
		const float Dmg = Kind == EExoShot::EnemyMissile ? Damage * 1.5f : Damage;
		AExoProjectile::Fire(GetWorld(), this, Origin, D * Speed, Kind, Dmg, 0.3f, Homing, bAuthoritative, 0, I.Range * 1.15f);
	}
}

void AExoNPC::MulticastShot_Implementation(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Dir, uint8 Count, EExoShot Kind, AActor* Homing)
{
	if (HasAuthority()) return;
	SpawnShots(Origin, Dir, Count, Kind, Homing, false);
}
