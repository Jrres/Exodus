#include "ExoLoot.h"
#include "ExoData.h"
#include "ExoShip.h"
#include "ExoVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Runtime/Launch/Resources/Version.h"

AExoLoot::AExoLoot()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 5
	SetNetUpdateFrequency(10.f);
#else
	NetUpdateFrequency = 10.f;
#endif
	NetCullDistanceSquared = FMath::Square(60000.f);
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Spinner = CreateDefaultSubobject<USceneComponent>(TEXT("Spinner"));
	Spinner->SetupAttachment(Root);
}

void AExoLoot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AExoLoot, Kind, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AExoLoot, MainRes, COND_InitialOnly);
	DOREPLIFETIME(AExoLoot, Amount);
}

AExoLoot* AExoLoot::SpawnLoot(UWorld* World, const FVector& Location, const FExoInventory& InItems, EExoLootKind InKind, float InLife, const FVector& InVelocity)
{
	if (!World || InItems.IsEmpty()) return nullptr;
	const FTransform T(FRotator(FMath::FRand() * 360.f, FMath::FRand() * 360.f, 0.f), Location);
	AExoLoot* L = World->SpawnActorDeferred<AExoLoot>(AExoLoot::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!L) return nullptr;
	L->Items = InItems;
	L->Items.Fix();
	L->Kind = InKind;
	L->Life = InLife;
	L->Velocity = InVelocity;
	L->Amount = InItems.Total();
	int32 Best = 0;
	for (int32 i = 0; i < ExoNumRes; i++) if (L->Items.Counts[i] > L->Items.Counts[Best]) Best = i;
	L->MainRes = (uint8)Best;
	L->FinishSpawning(T);
	return L;
}

void AExoLoot::BeginPlay()
{
	Super::BeginPlay();
	SpinRate = FMath::FRandRange(40.f, 120.f);
	if (GetNetMode() == NM_DedicatedServer) return;
	const FLinearColor ResCol = ExoData::Res((EExoRes)MainRes).Color;
	auto Add = [this](EExoShape S, FVector L, FRotator R, FVector Sc, FLinearColor C, bool bGlow = false)
	{
		Parts.Add(ExoVis::AddPart(this, Spinner, S, L, R, Sc, C, bGlow));
	};
	switch (Kind)
	{
	case EExoLootKind::Ore:
		Add(EExoShape::Cube, FVector::ZeroVector, FRotator(30, 20, 45), FVector(1.1f), ResCol * 0.7f);
		Add(EExoShape::Sphere, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.8f), ResCol, true);
		break;
	case EExoLootKind::Crate:
		Add(EExoShape::Cube, FVector::ZeroVector, FRotator::ZeroRotator, FVector(2.2f, 1.6f, 1.6f), FLinearColor(0.25f, 0.27f, 0.3f));
		Add(EExoShape::Cube, FVector::ZeroVector, FRotator::ZeroRotator, FVector(2.3f, 1.7f, 0.25f), ResCol, true);
		Add(EExoShape::Cube, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.25f, 1.7f, 1.7f), ResCol, true);
		break;
	case EExoLootKind::Cache:
	default:
		Add(EExoShape::Cylinder, FVector::ZeroVector, FRotator::ZeroRotator, FVector(2.f, 2.f, 1.2f), FLinearColor(0.3f, 0.25f, 0.1f));
		Add(EExoShape::Cylinder, FVector::ZeroVector, FRotator::ZeroRotator, FVector(2.1f, 2.1f, 0.25f), FLinearColor(1.f, 0.8f, 0.3f), true);
		Add(EExoShape::Sphere, FVector(0, 0, 80.f), FRotator::ZeroRotator, FVector(0.7f), ResCol, true);
		break;
	}
}

void AExoLoot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Spinner->AddLocalRotation(FRotator(SpinRate * 0.5f, SpinRate, 0.f) * DeltaSeconds);
	if (!HasAuthority()) return;

	Age += DeltaSeconds;
	if (Age > Life) { Destroy(); return; }

	// Magnet toward the closest ship that has room.
	AExoShip* Best = nullptr;
	float BestD = 3000.f;
	const FVector P = GetActorLocation();
	for (TActorIterator<AExoShip> It(GetWorld()); It; ++It)
	{
		if (!It->CanTakeLoot(Items)) continue;
		const float D = (float)FVector::Dist(It->GetActorLocation(), P);
		if (D < BestD) { BestD = D; Best = *It; }
	}
	if (Best)
	{
		if (BestD < 320.f)
		{
			Best->GiveItems(Items);
			Amount = Items.Total();
			if (Items.IsEmpty()) { Destroy(); return; }
		}
		const FVector Dir = (Best->GetActorLocation() - P).GetSafeNormal();
		Velocity = FMath::VInterpTo(Velocity, Dir * (2500.f + Best->GetVelocity().Size()), DeltaSeconds, 5.f);
	}
	else
	{
		Velocity *= FMath::Exp(-0.8f * DeltaSeconds);
	}
	SetActorLocation(P + Velocity * DeltaSeconds);
}
