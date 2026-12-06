#include "ExoVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Actor.h"

float ExoVis::GlowStrength = 12.f;

UStaticMesh* ExoVis::Mesh(EExoShape Shape)
{
	switch (Shape)
	{
	case EExoShape::Sphere:   return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	case EExoShape::Cylinder: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	case EExoShape::Cone:     return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	default:                  return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	}
}

UMaterialInterface* ExoVis::BaseMaterial()
{
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
}

UMaterialInterface* ExoVis::GlowMaterial()
{
	static bool bChecked = false;
	static TWeakObjectPtr<UMaterialInterface> Cached;
	if (!bChecked)
	{
		bChecked = true;
		// LOAD_NoWarn | LOAD_Quiet: it's fine if the project doesn't have it yet.
		Cached = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Exodus/M_ExoGlow.M_ExoGlow"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	return Cached.IsValid() ? Cached.Get() : BaseMaterial();
}

void ExoVis::SetPartColor(UStaticMeshComponent* Part, const FLinearColor& Color, bool bGlow)
{
	if (!Part) return;
	UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
	if (!MID)
	{
		MID = UMaterialInstanceDynamic::Create(bGlow ? GlowMaterial() : BaseMaterial(), Part);
		Part->SetMaterial(0, MID);
	}
	const bool bRealGlow = bGlow && GlowMaterial() != BaseMaterial();
	MID->SetVectorParameterValue(TEXT("Color"), bRealGlow ? Color * GlowStrength : Color);
}

UStaticMeshComponent* ExoVis::AddPart(AActor* Owner, USceneComponent* Parent, EExoShape Shape, const FVector& Loc, const FRotator& Rot,
	const FVector& Scale, const FLinearColor& Color, bool bGlow, bool bCollision)
{
	if (!Owner) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetStaticMesh(Mesh(Shape));
	if (Parent) C->SetupAttachment(Parent);
	C->SetRelativeLocationAndRotation(Loc, Rot);
	C->SetRelativeScale3D(Scale);
	C->SetGenerateOverlapEvents(false);
	C->SetCanEverAffectNavigation(false);
	if (bCollision)
	{
		C->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	C->SetCastShadow(false);
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(bGlow ? GlowMaterial() : BaseMaterial(), C);
	C->SetMaterial(0, MID);
	const bool bRealGlow = bGlow && GlowMaterial() != BaseMaterial();
	MID->SetVectorParameterValue(TEXT("Color"), bRealGlow ? Color * GlowStrength : Color);
	C->RegisterComponent();
	Owner->AddInstanceComponent(C);
	return C;
}

void ExoVis::DestroyParts(TArray<TObjectPtr<UStaticMeshComponent>>& Parts)
{
	for (UStaticMeshComponent* P : Parts) if (P) P->DestroyComponent();
	Parts.Reset();
}
