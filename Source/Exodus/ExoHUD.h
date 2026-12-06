// EXODUS - the whole interface, drawn on the Canvas (no UMG assets needed): flight HUD, radar,
// markers, hangar (ship upgrades), galaxy map, help and death screens.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ExoHUD.generated.h"

class AExoShip;
class AExoPlayerController;
class AExoUniverse;
class UFont;

UCLASS()
class EXODUS_API AExoHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** Hangar click test in viewport pixels: slot index, -2 for the close button, -1 for nothing. */
	int32 HangarHitTest(const FVector2D& Pos) const;

private:
	void DrawFlight(AExoShip* Ship, AExoUniverse* U);
	void DrawBars(AExoShip* Ship);
	void DrawZone(AExoShip* Ship);
	void DrawCrosshair(AExoShip* Ship);
	void DrawMarkers(AExoShip* Ship, AExoUniverse* U);
	void DrawRadar(AExoShip* Ship);
	void DrawCargo(AExoShip* Ship);
	void DrawAbilities(AExoShip* Ship);
	void DrawPrompts(AExoShip* Ship);
	void DrawFeed();
	void DrawDeath(AExoShip* Ship);
	void DrawHangar(AExoShip* Ship);
	void DrawMap(AExoShip* Ship, AExoUniverse* U);
	void DrawHelp();
	void UpdateGenesis(AExoShip* Ship, AExoUniverse* U);

	// helpers
	float S(float V) const { return V * Ui; }
	void Text(const FString& Str, float X, float Y, const FLinearColor& Color, float Scale = 1.f, bool bCenter = false, UFont* Font = nullptr);
	FVector2D TextSize(const FString& Str, float Scale = 1.f, UFont* Font = nullptr);
	void Box(float X, float Y, float W, float H, const FLinearColor& Color);
	void Frame(float X, float Y, float W, float H, const FLinearColor& Color, float Thick = 1.f);
	void Bar(float X, float Y, float W, float H, float Frac, const FLinearColor& Color, const FString& Label);
	void Circle(const FVector2D& C, float R, const FLinearColor& Color, int32 Segs = 48, float Thick = 1.f);
	void Diamond(const FVector2D& C, float R, const FLinearColor& Color, float Thick = 1.5f);
	/** Projects a world point; returns false if behind the camera. Off-screen points are clamped to the edge (bEdge = true). */
	bool ToScreen(const FVector& World, FVector2D& Out, bool& bEdge, float Margin = 40.f) const;
	AExoPlayerController* PC() const;

	float Ui = 1.f;
	float W = 1920.f, H = 1080.f;

	TArray<TPair<FBox2D, int32>> HangarButtons;
	float NextGenesisAt = 0.f;
	bool bGenesisFound = false;
	FVector GenesisLoc = FVector::ZeroVector;
};
