#include "ExoSector.h"
#include "ExoData.h"
#include "ExoVisuals.h"
#include "ExoUniverse.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AExoSector::AExoSector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AExoSector::Build(TSharedPtr<FExoSectorData> InData, AExoUniverse* Universe)
{
	Data = InData;
	Key = Data->Key;
	const FVector Origin = GetActorLocation();

	// ---- asteroids: one instanced component per resource type (each with its own tint)
	TMap<EExoRes, int32> IsmForRes;
	AsteroidSlot.SetNum(Data->Asteroids.Num());
	AsteroidHidden.Init(false, Data->Asteroids.Num());
	for (int32 i = 0; i < Data->Asteroids.Num(); i++)
	{
		const FExoAsteroidData& A = Data->Asteroids[i];
		int32* Found = IsmForRes.Find(A.Res);
		int32 IsmIndex;
		if (Found) IsmIndex = *Found;
		else
		{
			UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this);
			Ism->SetupAttachment(Root);
			Ism->SetStaticMesh(ExoVis::Mesh(EExoShape::Sphere));
			Ism->SetCollisionProfileName(TEXT("BlockAll"));
			Ism->SetGenerateOverlapEvents(false);
			Ism->SetCanEverAffectNavigation(false);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(ExoVis::BaseMaterial(), Ism);
			const FLinearColor ResCol = ExoData::Res(A.Res).Color;
			MID->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(0.09f, 0.085f, 0.08f), ResCol, 0.45f));
			Ism->SetMaterial(0, MID);
			Ism->RegisterComponent();
			AddInstanceComponent(Ism);
			IsmIndex = AsteroidIsms.Add(Ism);
			IsmToAsteroid.AddDefaulted();
			IsmForRes.Add(A.Res, IsmIndex);
		}
		const int32 Inst = AsteroidIsms[IsmIndex]->AddInstance(FTransform(A.Rotation, A.Location, A.Scale), true);
		IsmToAsteroid[IsmIndex].SetNum(FMath::Max(IsmToAsteroid[IsmIndex].Num(), Inst + 1));
		IsmToAsteroid[IsmIndex][Inst] = i;
		AsteroidSlot[i] = FIntPoint(IsmIndex, Inst);
	}

	// ---- celestial bodies
	for (const FExoBodyData& B : Data->Bodies)
	{
		const FVector L = B.Location - Origin;
		const float S = B.Radius / 50.f;
		if (B.Type == EExoBody::Planet)
		{
			ExoVis::AddPart(this, Root, EExoShape::Sphere, L, FRotator::ZeroRotator, FVector(S), B.C1, false, true);
			FRandomStream R((int32)GetTypeHash(B.Id));
			const int32 Patches = B.bHabitable ? 14 : 8;
			for (int32 i = 0; i < Patches; i++)
			{
				const FVector Dir = R.VRand();
				const float PS = S * (0.2f + R.FRand() * 0.25f);
				const FLinearColor C = B.bHabitable ? (i % 3 == 0 ? FLinearColor(0.9f, 0.95f, 1.f) : B.C2) : B.C2;
				ExoVis::AddPart(this, Root, EExoShape::Sphere, L + Dir * B.Radius * 0.88f, FRotator::ZeroRotator, FVector(PS, PS, PS * 0.6f), C);
			}
			if (B.bRing)
				ExoVis::AddPart(this, Root, EExoShape::Cylinder, L, FRotator(14.f, 20.f, 9.f), FVector(S * 1.7f, S * 1.7f, 0.04f), B.C1 * 0.7f);
			if (B.bHabitable)
			{
				// A green beacon so the discovery is unmistakable.
				ExoVis::AddPart(this, Root, EExoShape::Cylinder, L + FVector(0, 0, B.Radius + 1500), FRotator::ZeroRotator, FVector(1.f, 1.f, 30.f), FLinearColor(0.3f, 1.f, 0.55f), true);
				UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
				Light->SetupAttachment(Root);
				Light->SetRelativeLocation(L + FVector(0, 0, B.Radius * 1.5f));
				Light->SetUseInverseSquaredFalloff(false);
				Light->SetLightFalloffExponent(2.f);
				Light->SetAttenuationRadius(B.Radius * 6.f);
				Light->SetIntensity(15.f);
				Light->SetLightColor(FLinearColor(0.4f, 1.f, 0.6f));
				Light->RegisterComponent();
			}
		}
		else if (B.Type == EExoBody::Star)
		{
			ExoVis::AddPart(this, Root, EExoShape::Sphere, L, FRotator::ZeroRotator, FVector(S), B.C1, true, true);
			UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(Root);
			Light->SetRelativeLocation(L);
			Light->SetUseInverseSquaredFalloff(false);
			Light->SetLightFalloffExponent(1.5f);
			Light->SetAttenuationRadius(B.Radius * 25.f);
			Light->SetIntensity(30.f);
			Light->SetLightColor(B.C1);
			Light->SetCastShadows(false);
			Light->RegisterComponent();
		}
		else // black hole: dark core with spinning accretion discs
		{
			ExoVis::AddPart(this, Root, EExoShape::Sphere, L, FRotator::ZeroRotator, FVector(S), FLinearColor(0.002f, 0.002f, 0.004f));
			const FLinearColor Cols[3] = { FLinearColor(1.f, 0.55f, 0.2f), FLinearColor(0.6f, 0.3f, 1.f), FLinearColor(1.f, 0.35f, 0.15f) };
			for (int32 i = 0; i < 3; i++)
			{
				const float DS = S * (2.2f + i * 0.9f);
				Spinners.Add(ExoVis::AddPart(this, Root, EExoShape::Cylinder, L, FRotator(10.f + i * 7.f, i * 50.f, 5.f), FVector(DS, DS, 0.02f), Cols[i], true));
			}
			SetActorTickEnabled(true);
		}
	}

	// ---- ruins and wrecks
	SiteActive.Init(false, Data->Sites.Num());
	for (int32 SiteIdx = 0; SiteIdx < Data->Sites.Num(); SiteIdx++)
	{
		const FExoSiteData& Site = Data->Sites[SiteIdx];
		const FVector L = Site.Location - Origin;
		const bool bRuin = Site.Type == EExoSite::Ruin;
		const FLinearColor Stone = bRuin ? FLinearColor(0.16f, 0.14f, 0.09f) : FLinearColor(0.1f, 0.11f, 0.13f);
		for (const FTransform& T : Site.Pieces)
		{
			ExoVis::AddPart(this, Root, EExoShape::Cube, L + T.GetLocation(), T.Rotator(), T.GetScale3D(), Stone, false, true);
			const FVector GS(T.GetScale3D().X * 0.9f, T.GetScale3D().Y * 1.04f, T.GetScale3D().Z * 0.12f);
			UStaticMeshComponent* Glow = ExoVis::AddPart(this, Root, EExoShape::Cube, L + T.GetLocation(), T.Rotator(), GS, FLinearColor(1.f, 0.8f, 0.25f), true);
			SiteGlows.Add(Glow);
			SiteGlowOwner.Add(SiteIdx);
		}
	}
}

void AExoSector::SetAsteroidHidden(int32 Index, bool bHidden)
{
	if (!AsteroidSlot.IsValidIndex(Index) || AsteroidHidden[Index] == bHidden || !Data.IsValid()) return;
	AsteroidHidden[Index] = bHidden;
	const FIntPoint Slot = AsteroidSlot[Index];
	UInstancedStaticMeshComponent* Ism = AsteroidIsms.IsValidIndex(Slot.X) ? AsteroidIsms[Slot.X].Get() : nullptr;
	if (!Ism) return;
	const FExoAsteroidData& A = Data->Asteroids[Index];
	// Shrink to (almost) nothing instead of removing, so instance indices stay stable.
	const FVector Scale = bHidden ? FVector(0.001f) : A.Scale;
	Ism->UpdateInstanceTransform(Slot.Y, FTransform(A.Rotation, A.Location, Scale), true, true, true);
}

void AExoSector::SetSiteActive(int32 Index, bool bActive)
{
	if (!SiteActive.IsValidIndex(Index) || SiteActive[Index] == bActive) return;
	SiteActive[Index] = bActive;
	// Untouched ruins glow gold; once triggered (looted / guarded) they go dark until they reset.
	for (int32 i = 0; i < SiteGlows.Num(); i++)
		if (SiteGlowOwner[i] == Index)
			ExoVis::SetPartColor(SiteGlows[i], bActive ? FLinearColor(0.08f, 0.06f, 0.03f) : FLinearColor(1.f, 0.8f, 0.25f), !bActive);
}

int32 AExoSector::AsteroidFromHit(const UPrimitiveComponent* Comp, int32 Item) const
{
	for (int32 i = 0; i < AsteroidIsms.Num(); i++)
		if (AsteroidIsms[i] == Comp && IsmToAsteroid[i].IsValidIndex(Item)) return IsmToAsteroid[i][Item];
	return INDEX_NONE;
}

void AExoSector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 i = 0; i < Spinners.Num(); i++)
		if (Spinners[i]) Spinners[i]->AddLocalRotation(FRotator(0.f, (12.f + i * 9.f) * DeltaSeconds, 0.f));
}
