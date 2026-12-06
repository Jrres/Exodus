// EXODUS - procedural visuals built from the engine's basic shapes, so the game runs with zero art assets.
// Replace these with real meshes later: every visual is created through AddPart().
#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class USceneComponent;

enum class EExoShape : uint8 { Cube, Sphere, Cylinder, Cone };

namespace ExoVis
{
	/** Multiplier for glowing parts (set from AExoUniverse config). */
	extern float GlowStrength;

	UStaticMesh* Mesh(EExoShape Shape);
	/** Opaque lit material with a "Color" vector parameter (/Engine/BasicShapes/BasicShapeMaterial). */
	UMaterialInterface* BaseMaterial();
	/** Optional emissive material you create at /Game/Exodus/M_ExoGlow with a "Color" vector parameter. Falls back to BaseMaterial. */
	UMaterialInterface* GlowMaterial();

	/**
	 * Adds a coloured primitive under Parent. Basic shapes are 100uu in size, centred, and Cone/Cylinder point along +Z.
	 * Use FRotator(-90,0,0) to point a cone/cylinder along +X (ship forward).
	 */
	UStaticMeshComponent* AddPart(AActor* Owner, USceneComponent* Parent, EExoShape Shape, const FVector& Loc, const FRotator& Rot,
		const FVector& Scale, const FLinearColor& Color, bool bGlow = false, bool bCollision = false);

	void SetPartColor(UStaticMeshComponent* Part, const FLinearColor& Color, bool bGlow);
	void DestroyParts(TArray<TObjectPtr<UStaticMeshComponent>>& Parts);
}
