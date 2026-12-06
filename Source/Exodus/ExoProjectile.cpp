#include "ExoProjectile.h"
#include "ExoShip.h"
#include "ExoNPC.h"
#include "ExoSector.h"
#include "ExoUniverse.h"
#include "ExoVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"

namespace
{
	FLinearColor ProjBoltColor(int32 WeaponLevel)
	{
		static const FLinearColor Cols[] = {
			FLinearColor(0.4f, 0.9f, 1.f), FLinearColor(0.4f, 0.9f, 1.f), FLinearColor(0.3f, 1.f, 0.5f), FLinearColor(1.f, 0.9f, 0.3f),
			FLinearColor(1.f, 0.5f, 0.2f), FLinearColor(1.f, 0.3f, 0.9f), FLinearColor(1.f, 1.f, 1.f) };
		return Cols[FMath::Clamp(WeaponLevel, 0, 6)];
	}
}

AExoProjectile::AExoProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

AExoProjectile* AExoProjectile::Fire(UWorld* World, AActor* InShooter, const FVector& Origin, const FVector& InVelocity, EExoShot InKind,
	float InDamage, float InMineMult, AActor* InHoming, bool bInAuthoritative, int32 WeaponLevel, float MaxRange)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AExoProjectile* Pr = World->SpawnActor<AExoProjectile>(AExoProjectile::StaticClass(), Origin, InVelocity.Rotation(), P);
	if (!Pr) return nullptr;
	Pr->Shooter = InShooter;
	Pr->Homing = InHoming;
	Pr->Velocity = InVelocity;
	Pr->Kind = InKind;
	Pr->Damage = InDamage;
	Pr->MineMult = InMineMult;
	Pr->bAuthoritative = bInAuthoritative;
	const float Speed = FMath::Max(1.f, (float)InVelocity.Size());
	const bool bMissile = Pr->IsMissile();
	Pr->Life = MaxRange > 0.f ? MaxRange / Speed : (bMissile ? 6.f : 1.6f);

	switch (InKind)
	{
	case EExoShot::Bolt: Pr->Color = ProjBoltColor(WeaponLevel); break;
	case EExoShot::Missile: Pr->Color = FLinearColor(1.f, 0.7f, 0.3f); break;
	case EExoShot::EnemyBolt: Pr->Color = FLinearColor(1.f, 0.25f, 0.2f); break;
	default: Pr->Color = FLinearColor(1.f, 0.3f, 0.6f); break;
	}

	if (World->GetNetMode() != NM_DedicatedServer)
	{
		const FRotator AlongX(-90.f, 0.f, 0.f);
		if (bMissile)
		{
			Pr->Body = ExoVis::AddPart(Pr, Pr->Root, EExoShape::Cylinder, FVector::ZeroVector, AlongX, FVector(0.4f, 0.4f, 1.6f), FLinearColor(0.2f, 0.2f, 0.22f));
			ExoVis::AddPart(Pr, Pr->Root, EExoShape::Sphere, FVector(-90.f, 0, 0), FRotator::ZeroRotator, FVector(0.6f), Pr->Color, true);
		}
		else
		{
			Pr->Body = ExoVis::AddPart(Pr, Pr->Root, EExoShape::Cylinder, FVector::ZeroVector, AlongX, FVector(0.25f, 0.25f, 4.5f), Pr->Color, true);
		}
		Pr->Light = NewObject<UPointLightComponent>(Pr);
		Pr->Light->SetupAttachment(Pr->Root);
		Pr->Light->SetIntensityUnits(ELightUnits::Unitless);
		Pr->Light->SetIntensity(bMissile ? 6000.f : 2500.f);
		Pr->Light->SetAttenuationRadius(bMissile ? 1500.f : 900.f);
		Pr->Light->SetLightColor(Pr->Color);
		Pr->Light->SetCastShadows(false);
		Pr->Light->RegisterComponent();
	}
	return Pr;
}

void AExoProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age > Life)
	{
		if (IsMissile() && bAuthoritative)
			if (AExoUniverse* U = AExoUniverse::Get(this)) U->MulticastFx(GetActorLocation(), 300.f, Color, EExoFx::Hit);
		Destroy();
		return;
	}

	// Missiles steer toward their target after a short arming delay.
	if (IsMissile() && Age > 0.25f)
	{
		AActor* H = Homing.Get();
		bool bValid = H != nullptr;
		if (const AExoShip* S = Cast<AExoShip>(H)) bValid = !S->IsDead();
		if (bValid)
		{
			const float Speed = (float)Velocity.Size();
			const FVector Want = (H->GetActorLocation() - GetActorLocation()).GetSafeNormal();
			const float Turn = Kind == EExoShot::Missile ? 2.6f : 1.6f;
			const FVector NewDir = FMath::VInterpNormalRotationTo(Velocity.GetSafeNormal(), Want, DeltaSeconds, FMath::RadiansToDegrees(Turn));
			Velocity = NewDir * FMath::Min(Speed + 3000.f * DeltaSeconds, Kind == EExoShot::Missile ? 11000.f : 6500.f);
		}
	}

	const FVector Start = GetActorLocation();
	const FVector End = Start + Velocity * DeltaSeconds;

	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_Pawn);
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ExoProjectile), false, this);
	if (AActor* S = Shooter.Get()) Q.AddIgnoredActor(S);

	FHitResult Hit;
	const float Radius = IsMissile() ? 60.f : 35.f;
	if (GetWorld()->SweepSingleByObjectType(Hit, Start, End, FQuat::Identity, Obj, FCollisionShape::MakeSphere(Radius), Q))
	{
		// Enemy shots pass through other enemies; ruins/station glow parts have no collision anyway.
		if (IsEnemyShot() && Cast<AExoNPC>(Hit.GetActor()))
		{
			SetActorLocationAndRotation(End, Velocity.Rotation());
			return;
		}
		Impact(Hit);
		return;
	}
	SetActorLocationAndRotation(End, Velocity.Rotation());
}

void AExoProjectile::Impact(const FHitResult& Hit)
{
	if (bAuthoritative)
	{
		AActor* Other = Hit.GetActor();
		AExoUniverse* U = AExoUniverse::Get(this);
		if (AExoShip* Ship = Cast<AExoShip>(Other))
		{
			Ship->TakeDamage(Damage, FDamageEvent(), nullptr, Shooter.Get());
		}
		else if (AExoNPC* Npc = Cast<AExoNPC>(Other))
		{
			if (!IsEnemyShot()) Npc->TakeDamage(Damage, FDamageEvent(), nullptr, Shooter.Get());
		}
		else if (AExoSector* Sector = Cast<AExoSector>(Other))
		{
			const int32 Index = Sector->AsteroidFromHit(Hit.GetComponent(), Hit.Item);
			if (Index != INDEX_NONE && U && !IsEnemyShot())
				U->DamageAsteroid(Sector->Key, Index, Damage * MineMult, Cast<AExoShip>(Shooter.Get()));
		}
		if (U) U->MulticastFx(Hit.ImpactPoint, IsMissile() ? 700.f : 220.f, Color, IsMissile() ? EExoFx::Explosion : EExoFx::Hit);
	}
	Destroy();
}
