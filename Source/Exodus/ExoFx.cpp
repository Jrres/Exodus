#include "ExoFx.h"
#include "ExoVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"

AExoFx::AExoFx()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AExoFx::Init(float InSize, const FLinearColor& InColor, EExoFx InKind)
{
	Size = FMath::Max(40.f, InSize);
	Kind = InKind;
	int32 Count = 0;
	float Speed = 0.f;
	switch (Kind)
	{
	case EExoFx::Hit:       Life = 0.25f; Count = 4;  Speed = 1500.f; break;
	case EExoFx::Warp:      Life = 0.8f;  Count = 14; Speed = 6000.f; break;
	case EExoFx::LevelUp:   Life = 1.0f;  Count = 16; Speed = 2500.f; break;
	case EExoFx::RockBurst: Life = 0.9f;  Count = 10; Speed = 1200.f + Size * 2.f; break;
	default:                Life = 0.9f;  Count = 14; Speed = 1500.f + Size * 4.f; break;
	}
	// A bright core sphere that expands and fades, plus debris sparks flying outward.
	Parts.Add(ExoVis::AddPart(this, Root, EExoShape::Sphere, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Size / 100.f), InColor, true));
	Velocities.Add(FVector::ZeroVector);
	for (int32 i = 0; i < Count; i++)
	{
		const float S = FMath::FRandRange(0.15f, 0.45f) * FMath::Clamp(Size / 300.f, 0.4f, 3.f);
		Parts.Add(ExoVis::AddPart(this, Root, Kind == EExoFx::RockBurst ? EExoShape::Cube : EExoShape::Sphere, FVector::ZeroVector,
			FRotator(FMath::FRand() * 360, FMath::FRand() * 360, 0), FVector(S), i % 3 == 0 ? FLinearColor::White : InColor, Kind != EExoFx::RockBurst));
		Velocities.Add(FMath::VRand() * Speed * FMath::FRandRange(0.3f, 1.f));
	}
	if (Kind != EExoFx::Hit)
	{
		Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(Root);
		Light->SetUseInverseSquaredFalloff(false);
		Light->SetAttenuationRadius(Size * 12.f);
		LightBase = Kind == EExoFx::RockBurst ? 4.f : 20.f;
		Light->SetIntensity(LightBase);
		Light->SetLightColor(InColor);
		Light->SetCastShadows(false);
		Light->RegisterComponent();
	}
}

void AExoFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float T = Age / Life;
	if (T >= 1.f) { Destroy(); return; }
	if (Parts.Num() && Parts[0])
	{
		const float Grow = Kind == EExoFx::Warp ? 1.f + T * 10.f : 1.f + T * 2.5f;
		Parts[0]->SetRelativeScale3D(FVector(Size / 100.f * Grow * (1.f - T * 0.8f)));
	}
	for (int32 i = 1; i < Parts.Num(); i++)
	{
		if (!Parts[i]) continue;
		Parts[i]->AddRelativeLocation(Velocities[i] * DeltaSeconds);
		Velocities[i] *= FMath::Exp(-2.f * DeltaSeconds);
		Parts[i]->SetRelativeScale3D(Parts[i]->GetRelativeScale3D() * FMath::Max(0.f, 1.f - DeltaSeconds * 1.5f));
	}
	if (Light) Light->SetIntensity(LightBase * (1.f - T));
}
