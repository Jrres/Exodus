#include "ExoHUD.h"
#include "ExoShip.h"
#include "ExoNPC.h"
#include "ExoLoot.h"
#include "ExoData.h"
#include "ExoMovement.h"
#include "ExoUniverse.h"
#include "ExoWorldGen.h"
#include "ExoPlayerController.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"

namespace
{
	const FLinearColor HCyan(0.56f, 0.89f, 1.f);
	const FLinearColor HPanel(0.02f, 0.04f, 0.08f, 0.72f);
	const FLinearColor HDim(0.6f, 0.68f, 0.78f);
	const FLinearColor HRed(1.f, 0.35f, 0.35f);
	const FLinearColor HGreen(0.49f, 1.f, 0.61f);
	const FLinearColor HGold(1.f, 0.85f, 0.4f);
	const FLinearColor HPurple(0.75f, 0.55f, 1.f);

	FString HudDist(double D)
	{
		return D >= 100000.0 ? FString::Printf(TEXT("%.0fk"), D / 1000.0) : D >= 1000.0 ? FString::Printf(TEXT("%.1fk"), D / 1000.0) : FString::Printf(TEXT("%.0f"), D);
	}

	FString HudClassName(int32 C)
	{
		return C < 6 ? TEXT("SCRAPPER") : C < 14 ? TEXT("CORVETTE") : C < 24 ? TEXT("FRIGATE") : C < 34 ? TEXT("VANGUARD") : TEXT("ASCENDANT");
	}
}

AExoPlayerController* AExoHUD::PC() const { return Cast<AExoPlayerController>(PlayerOwner); }

// ------------------------------------------------------------------------------------ helpers

void AExoHUD::Text(const FString& Str, float X, float Y, const FLinearColor& Color, float Scale, bool bCenter, UFont* Font)
{
	if (!Font) Font = GEngine->GetMediumFont();
	const float Sc = Scale * Ui;
	if (bCenter)
	{
		float TW, TH;
		GetTextSize(Str, TW, TH, Font, Sc);
		X -= TW * 0.5f;
	}
	DrawText(Str, FLinearColor(0, 0, 0, 0.8f * Color.A), X + 1.5f, Y + 1.5f, Font, Sc);
	DrawText(Str, Color, X, Y, Font, Sc);
}

FVector2D AExoHUD::TextSize(const FString& Str, float Scale, UFont* Font)
{
	if (!Font) Font = GEngine->GetMediumFont();
	float TW, TH;
	GetTextSize(Str, TW, TH, Font, Scale * Ui);
	return FVector2D(TW, TH);
}

void AExoHUD::Box(float X, float Y, float BW, float BH, const FLinearColor& Color) { DrawRect(Color, X, Y, BW, BH); }

void AExoHUD::Frame(float X, float Y, float FW, float FH, const FLinearColor& Color, float Thick)
{
	DrawLine(X, Y, X + FW, Y, Color, Thick);
	DrawLine(X + FW, Y, X + FW, Y + FH, Color, Thick);
	DrawLine(X + FW, Y + FH, X, Y + FH, Color, Thick);
	DrawLine(X, Y + FH, X, Y, Color, Thick);
}

void AExoHUD::Bar(float X, float Y, float BW, float BH, float Frac, const FLinearColor& Color, const FString& Label)
{
	Box(X, Y, BW, BH, FLinearColor(0, 0, 0, 0.55f));
	Box(X, Y, BW * FMath::Clamp(Frac, 0.f, 1.f), BH, Color);
	Frame(X, Y, BW, BH, FLinearColor(1, 1, 1, 0.25f));
	if (!Label.IsEmpty()) Text(Label, X + S(6), Y + BH * 0.5f - S(8), FLinearColor::White, 0.75f, false, GEngine->GetSmallFont());
}

void AExoHUD::Circle(const FVector2D& C, float R, const FLinearColor& Color, int32 Segs, float Thick)
{
	FVector2D Prev = C + FVector2D(R, 0);
	for (int32 i = 1; i <= Segs; i++)
	{
		const float A = 2.f * PI * i / Segs;
		const FVector2D P = C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
		DrawLine(Prev.X, Prev.Y, P.X, P.Y, Color, Thick);
		Prev = P;
	}
}

void AExoHUD::Diamond(const FVector2D& C, float R, const FLinearColor& Color, float Thick)
{
	DrawLine(C.X, C.Y - R, C.X + R, C.Y, Color, Thick);
	DrawLine(C.X + R, C.Y, C.X, C.Y + R, Color, Thick);
	DrawLine(C.X, C.Y + R, C.X - R, C.Y, Color, Thick);
	DrawLine(C.X - R, C.Y, C.X, C.Y - R, Color, Thick);
}

bool AExoHUD::ToScreen(const FVector& World, FVector2D& Out, bool& bEdge, float Margin) const
{
	bEdge = false;
	if (!PlayerOwner || !PlayerOwner->PlayerCameraManager || !Canvas) return false;
	const FVector CamLoc = PlayerOwner->PlayerCameraManager->GetCameraLocation();
	const FRotator CamRot = PlayerOwner->PlayerCameraManager->GetCameraRotation();
	const FVector Dir = World - CamLoc;
	const bool bBehind = FVector::DotProduct(Dir, CamRot.Vector()) <= 0.f;
	const FVector2D Center(W * 0.5f, H * 0.5f);
	if (!bBehind)
	{
		const FVector P = Canvas->Project(World);
		Out = FVector2D(P.X, P.Y);
		if (Out.X >= Margin && Out.X <= W - Margin && Out.Y >= Margin && Out.Y <= H - Margin) return true;
	}
	// Off screen: clamp to the screen edge along the direction from the centre.
	const FVector Local = CamRot.UnrotateVector(Dir);
	FVector2D D(Local.Y, -Local.Z);
	if (D.IsNearlyZero()) D = FVector2D(0, 1);
	D.Normalize();
	const float Hx = W * 0.5f - Margin, Hy = H * 0.5f - Margin;
	const float T = FMath::Min(FMath::Abs(D.X) > KINDA_SMALL_NUMBER ? Hx / FMath::Abs(D.X) : 1e9f, FMath::Abs(D.Y) > KINDA_SMALL_NUMBER ? Hy / FMath::Abs(D.Y) : 1e9f);
	Out = Center + D * T;
	bEdge = true;
	return true;
}

// ------------------------------------------------------------------------------------ main

void AExoHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	W = Canvas->ClipX;
	H = Canvas->ClipY;
	Ui = FMath::Clamp(H / 1080.f, 0.6f, 2.5f);
	HangarButtons.Reset();

	AExoShip* Ship = PlayerOwner ? Cast<AExoShip>(PlayerOwner->GetPawn()) : nullptr;
	AExoUniverse* U = AExoUniverse::Get(this);
	if (!Ship)
	{
		Text(TEXT("Connecting to the Ark..."), W * 0.5f, H * 0.5f, HCyan, 1.4f, true);
		return;
	}
	UpdateGenesis(Ship, U);

	AExoPlayerController* P = PC();
	if (P && P->bMap) { DrawMap(Ship, U); DrawFeed(); return; }

	DrawFlight(Ship, U);
	if (Ship->IsDead()) DrawDeath(Ship);
	if (P && P->bHangar) DrawHangar(Ship);
	if (P && P->bHelp) DrawHelp();
}

void AExoHUD::DrawFlight(AExoShip* Ship, AExoUniverse* U)
{
	DrawMarkers(Ship, U);
	if (!Ship->IsDead()) DrawCrosshair(Ship);
	DrawBars(Ship);
	DrawZone(Ship);
	DrawRadar(Ship);
	DrawCargo(Ship);
	DrawAbilities(Ship);
	DrawPrompts(Ship);
	DrawFeed();
}

void AExoHUD::UpdateGenesis(AExoShip* Ship, AExoUniverse* U)
{
	if (!Ship->Stats.bGenesis || !U) { bGenesisFound = false; return; }
	const float T = GetWorld()->GetRealTimeSeconds();
	if (T < NextGenesisAt) return;
	NextGenesisAt = T + 3.f;
	bGenesisFound = ExoWorldGen::FindNearestHabitable(U->Seed, Ship->GetActorLocation(), 60, GenesisLoc);
}

// ------------------------------------------------------------------------------------ flight HUD

void AExoHUD::DrawBars(AExoShip* Ship)
{
	const FExoShipStats& St = Ship->Stats;
	const float X = S(24), Y = S(24), BW = S(300), BH = S(18), Gap = S(24);
	Box(X - S(10), Y - S(10), BW + S(20), S(150), HPanel);
	Text(FString::Printf(TEXT("%s  |  %s  CLASS %d"), *Ship->PilotName, *HudClassName(Ship->ShipClass), Ship->ShipClass), X, Y - S(4), ExoData::ClassColor(Ship->ShipClass), 0.8f);
	float Yy = Y + S(22);
	Bar(X, Yy, BW, BH, Ship->Hull / FMath::Max(1.f, St.MaxHull), FLinearColor(0.9f, 0.3f, 0.25f), FString::Printf(TEXT("HULL %d / %d"), FMath::CeilToInt(Ship->Hull), FMath::RoundToInt(St.MaxHull)));
	Yy += Gap;
	Bar(X, Yy, BW, BH, Ship->Shield / FMath::Max(1.f, St.MaxShield), FLinearColor(0.3f, 0.7f, 1.f), FString::Printf(TEXT("SHIELD %d / %d"), FMath::CeilToInt(Ship->Shield), FMath::RoundToInt(St.MaxShield)));
	Yy += Gap;
	Bar(X, Yy, BW, BH, Ship->Fuel / FMath::Max(1.f, St.FuelCap), FLinearColor(1.f, 0.7f, 0.2f), FString::Printf(TEXT("FUEL %d / %d"), FMath::FloorToInt(Ship->Fuel), FMath::RoundToInt(St.FuelCap)));
	Yy += Gap;
	const int32 Need = ExoData::XpForLevel(Ship->Level);
	Bar(X, Yy, BW, S(10), (float)Ship->Xp / FMath::Max(1, Need), HGold, FString());
	Text(FString::Printf(TEXT("PILOT LV %d   %d / %d XP"), Ship->Level, Ship->Xp, Need), X, Yy + S(12), HGold, 0.7f, false, GEngine->GetSmallFont());
	const float Speed = Ship->GetVelocity().Size();
	Text(FString::Printf(TEXT("SPEED %d"), FMath::RoundToInt(Speed / 10.f)), X + BW - S(90), Yy + S(12), HDim, 0.7f, false, GEngine->GetSmallFont());
}

void AExoHUD::DrawZone(AExoShip* Ship)
{
	const FExoZone& Z = ExoData::ZoneAt(Ship->GetActorLocation());
	const FLinearColor Col = Z.bSafe ? HGreen : (Z.Tier >= 4 ? HRed : Z.Tier >= 2 ? HGold : HCyan);
	Text(FString(Z.Name).ToUpper(), W * 0.5f, S(18), Col, 1.3f, true);
	const FString Sub = Z.bSafe ? TEXT("SAFE ZONE - NO PVP") : FString::Printf(TEXT("%s  -  PVP ENABLED%s"), Z.Sub, Z.Radiation > 0 ? *FString::Printf(TEXT("  -  RADIATION %d"), Z.Radiation) : TEXT(""));
	Text(Sub, W * 0.5f, S(52), Col * 0.85f, 0.75f, true);
	const double R = FVector2D(Ship->GetActorLocation().X, Ship->GetActorLocation().Y).Size();
	Text(FString::Printf(TEXT("%s from the Ark"), *HudDist(R)), W * 0.5f, S(72), HDim, 0.7f, true, GEngine->GetSmallFont());

	float Y = S(100);
	const bool bBlink = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.8f) < 0.5f;
	for (const FString& Wn : Ship->Warnings)
	{
		if (bBlink) Text(FString::Printf(TEXT("!! %s !!"), *Wn), W * 0.5f, Y, HRed, 1.f, true);
		Y += S(26);
	}
}

void AExoHUD::DrawCrosshair(AExoShip* Ship)
{
	const FVector Aim = Ship->GetAimRotation().Vector();
	FVector2D C;
	bool bEdge;
	if (!ToScreen(Ship->GetActorLocation() + Aim * 20000.f, C, bEdge) || bEdge) C = FVector2D(W * 0.5f, H * 0.5f);
	const FLinearColor Col = Ship->bCharging ? HPurple : FLinearColor(1, 1, 1, 0.85f);
	const float G = S(6), L = S(14);
	DrawLine(C.X - G - L, C.Y, C.X - G, C.Y, Col, 2.f);
	DrawLine(C.X + G, C.Y, C.X + G + L, C.Y, Col, 2.f);
	DrawLine(C.X, C.Y - G - L, C.X, C.Y - G, Col, 2.f);
	DrawLine(C.X, C.Y + G, C.X, C.Y + G + L, Col, 2.f);
	Box(C.X - 1.5f, C.Y - 1.5f, 3.f, 3.f, Col);
	if (Ship->bCharging)
	{
		const float Left = FMath::Max(0.f, Ship->ChargeEndAt - Ship->Now());
		Text(FString::Printf(TEXT("HYPERJUMP IN %.1f  -  range %s"), Left, *HudDist(Ship->Stats.HyperRange)), C.X, C.Y + S(36), HPurple, 0.9f, true);
	}

	// Recent pickups next to the crosshair.
	if (AExoPlayerController* P = PC())
	{
		float Y = C.Y - S(30);
		for (const FExoPickupLine& L2 : P->Pickups)
		{
			const FExoResInfo& RI = ExoData::Res(L2.Res);
			Text(FString::Printf(TEXT("+%d %s"), L2.Amount, RI.Name), C.X + S(60), Y, RI.Color, 0.8f);
			Y += S(20);
		}
	}
}

void AExoHUD::DrawMarkers(AExoShip* Ship, AExoUniverse* U)
{
	const FVector Me = Ship->GetActorLocation();
	FVector2D P;
	bool bEdge;
	auto Marker = [&](const FVector& Loc, const FString& Label, const FLinearColor& Col, bool bAlwaysEdge, float Size)
	{
		if (!ToScreen(Loc, P, bEdge)) return;
		if (bEdge && !bAlwaysEdge) return;
		Diamond(P, S(Size), Col, 2.f);
		const FString L2 = FString::Printf(TEXT("%s  %s"), *Label, *HudDist(FVector::Dist(Me, Loc)));
		Text(L2, P.X, P.Y + S(Size + 4), Col, 0.7f, true, GEngine->GetSmallFont());
	};

	// The Ark is always marked.
	Marker(FVector::ZeroVector, Ship->bDocked ? TEXT("ARK (DOCKED)") : TEXT("ARK"), HGreen, true, 9);

	if (U)
	{
		U->ForEachBodyNear(Me, [&](const FExoBodyData& B)
		{
			const double D = FVector::Dist(Me, B.Location);
			if (D > Ship->Stats.Radar * 2.5f) return;
			const TCHAR* Kind = B.Type == EExoBody::Star ? TEXT("STAR") : B.Type == EExoBody::BlackHole ? TEXT("BLACK HOLE") : B.bHabitable ? TEXT("HABITABLE") : TEXT("PLANET");
			const FLinearColor Col = B.bHabitable ? HGreen : B.Type == EExoBody::BlackHole ? HPurple : B.Type == EExoBody::Star ? HGold : HDim;
			Marker(B.Location, FString::Printf(TEXT("%s [%s]"), *B.Name, Kind), Col, B.bHabitable, 7);
		});
		U->ForEachSiteNear(Me, [&](const FExoSiteData& Site, int32 Index, FIntPoint Key)
		{
			if (FVector::Dist(Me, Site.Location) > Ship->Stats.Radar) return;
			const bool bActive = U->IsSiteActive(Key, Index);
			Marker(Site.Location, Site.Type == EExoSite::Ruin ? (bActive ? TEXT("RUIN (looted)") : TEXT("ANCIENT RUIN")) : TEXT("WRECK"), bActive ? HDim : HGold, false, 6);
		});
		for (const FExoDiscovery& D : U->Discoveries)
			Marker(D.Location, FString::Printf(TEXT("NEW EARTH: %s (by %s)"), *D.Name, *D.By), HGreen, true, 11);
	}
	if (bGenesisFound) Marker(GenesisLoc, TEXT("GENESIS SIGNAL"), HGreen, true, 12);

	// Enemies: health bars.
	for (TActorIterator<AExoNPC> It(GetWorld()); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		const double D = FVector::Dist(Me, L);
		if (D > 30000.0 || !ToScreen(L + FVector(0, 0, It->GetRadius() + 150.f), P, bEdge) || bEdge) continue;
		const float BW = S(70);
		Bar(P.X - BW * 0.5f, P.Y, BW, S(6), It->Hp / FMath::Max(1.f, It->MaxHp), HRed, FString());
		Text(FString::Printf(TEXT("%s T%d"), It->Info().Name, It->Tier), P.X, P.Y - S(18), HRed, 0.65f, true, GEngine->GetSmallFont());
	}
	// Other pilots.
	for (TActorIterator<AExoShip> It(GetWorld()); It; ++It)
	{
		if (*It == Ship || It->IsDead()) continue;
		const FVector L = It->GetActorLocation();
		const double D = FVector::Dist(Me, L);
		if (D > 60000.0 || !ToScreen(L + FVector(0, 0, 450.f), P, bEdge)) continue;
		const bool bHostile = !It->IsInSafeZone() && !Ship->IsInSafeZone();
		const FLinearColor Col = bHostile ? FLinearColor(1.f, 0.5f, 0.3f) : HCyan;
		if (bEdge) { Diamond(P, S(5), Col); continue; }
		const float BW = S(80);
		Bar(P.X - BW * 0.5f, P.Y, BW, S(5), It->Hull / FMath::Max(1.f, It->Stats.MaxHull), FLinearColor(0.9f, 0.3f, 0.25f), FString());
		Bar(P.X - BW * 0.5f, P.Y + S(6), BW, S(4), It->Shield / FMath::Max(1.f, It->Stats.MaxShield), FLinearColor(0.3f, 0.7f, 1.f), FString());
		Text(FString::Printf(TEXT("%s  LV%d  %s"), *It->PilotName, It->Level, *HudClassName(It->ShipClass)), P.X, P.Y - S(20), Col, 0.7f, true, GEngine->GetSmallFont());
	}
}

void AExoHUD::DrawRadar(AExoShip* Ship)
{
	const float R = S(105);
	const FVector2D C(W - R - S(24), H - R - S(24));
	const float Range = Ship->Stats.Radar;
	// Filled background (approximated with a square + rings to stay asset-free).
	Box(C.X - R, C.Y - R, R * 2, R * 2, HPanel);
	Circle(C, R, HCyan * 0.8f, 48, 1.5f);
	Circle(C, R * 0.5f, FLinearColor(0.56f, 0.89f, 1.f, 0.25f), 32);
	DrawLine(C.X - R, C.Y, C.X + R, C.Y, FLinearColor(1, 1, 1, 0.08f));
	DrawLine(C.X, C.Y - R, C.X, C.Y + R, FLinearColor(1, 1, 1, 0.08f));
	Text(FString::Printf(TEXT("RADAR %s"), *HudDist(Range)), C.X, C.Y + R + S(2), HDim, 0.6f, true, GEngine->GetSmallFont());

	const FVector Me = Ship->GetActorLocation();
	const float Yaw = Ship->GetAimRotation().Yaw;
	auto Plot = [&](const FVector& L, const FLinearColor& Col, float Size, bool bClamp)
	{
		FVector D = L - Me;
		D = FRotator(0, -Yaw, 0).RotateVector(D);  // ship-forward is up
		FVector2D P(D.Y, -D.X);
		P *= R / Range;
		if (P.Size() > R) { if (!bClamp) return; P = P.GetSafeNormal() * R; }
		const float Sz = S(Size);
		Box(C.X + P.X - Sz * 0.5f, C.Y + P.Y - Sz * 0.5f, Sz, Sz, Col);
		// Height hint
		if (FMath::Abs(D.Z) > 2000.f) DrawLine(C.X + P.X, C.Y + P.Y, C.X + P.X, C.Y + P.Y + (D.Z > 0 ? -S(5) : S(5)), Col);
	};

	if (AExoUniverse* U = AExoUniverse::Get(this))
	{
		U->ForEachBodyNear(Me, [&](const FExoBodyData& B)
		{
			const FLinearColor Col = B.bHabitable ? HGreen : B.Type == EExoBody::BlackHole ? HPurple : B.Type == EExoBody::Star ? HGold : HDim;
			Plot(B.Location, Col, 7, false);
		});
	}
	for (TActorIterator<AExoLoot> It(GetWorld()); It; ++It) Plot(It->GetActorLocation(), ExoData::Res((EExoRes)It->MainRes).Color, 3, false);
	for (TActorIterator<AExoNPC> It(GetWorld()); It; ++It) Plot(It->GetActorLocation(), HRed, 5, false);
	for (TActorIterator<AExoShip> It(GetWorld()); It; ++It)
		if (*It != Ship && !It->IsDead()) Plot(It->GetActorLocation(), FLinearColor(1.f, 0.6f, 0.3f), 5, false);
	Plot(FVector::ZeroVector, HGreen, 6, true);
	// Me
	DrawLine(C.X, C.Y - S(7), C.X - S(5), C.Y + S(5), FLinearColor::White, 2.f);
	DrawLine(C.X, C.Y - S(7), C.X + S(5), C.Y + S(5), FLinearColor::White, 2.f);
}

void AExoHUD::DrawCargo(AExoShip* Ship)
{
	const float X = S(24);
	float Y = H - S(250);
	const bool bShowVault = Ship->bDocked;
	const FExoInventory& Inv = bShowVault ? Ship->Vault : Ship->Cargo;
	int32 Lines = 0;
	for (int32 i = 0; i < ExoNumRes; i++) if (Inv.Get((EExoRes)i) > 0) Lines++;
	const float BoxH = S(34) + S(19) * FMath::Max(1, Lines);
	Y = H - S(24) - BoxH - S(60);
	Box(X - S(10), Y - S(8), S(250), BoxH, HPanel);
	if (bShowVault) Text(TEXT("ARK VAULT"), X, Y, HGreen, 0.8f);
	else
	{
		const int32 T = Ship->Cargo.Total();
		const FLinearColor Col = T >= Ship->Stats.Cargo ? HRed : HCyan;
		Text(FString::Printf(TEXT("CARGO %d / %d"), T, Ship->Stats.Cargo), X, Y, Col, 0.8f);
	}
	Y += S(26);
	if (Lines == 0) Text(bShowVault ? TEXT("empty") : TEXT("empty - shoot asteroids to mine"), X, Y, HDim, 0.7f, false, GEngine->GetSmallFont());
	for (int32 i = 0; i < ExoNumRes; i++)
	{
		const int32 N = Inv.Get((EExoRes)i);
		if (N <= 0) continue;
		const FExoResInfo& RI = ExoData::Res((EExoRes)i);
		Box(X, Y + S(4), S(10), S(10), RI.Color);
		Text(FString::Printf(TEXT("%s"), RI.Name), X + S(18), Y, FLinearColor::White, 0.7f, false, GEngine->GetSmallFont());
		Text(FString::Printf(TEXT("%d"), N), X + S(200), Y, RI.Color, 0.7f, false, GEngine->GetSmallFont());
		Y += S(19);
	}
}

void AExoHUD::DrawAbilities(AExoShip* Ship)
{
	const float Now = Ship->Now();
	struct FAb { const TCHAR* Key; const TCHAR* Name; float Left; float Total; bool bAvail; };
	const UExoMovement* M = Ship->GetExoMovement();
	const FExoShipStats& St = Ship->Stats;
	TArray<FAb> Abs = {
		{ TEXT("LMB"), TEXT("BLASTERS"), 0.f, 1.f, true },
		{ TEXT("RMB"), TEXT("MISSILES"), FMath::Max(0.f, Ship->MissileReadyAt - Now), St.MissileCooldown, St.MissileCount > 0 },
		{ TEXT("SHIFT"), TEXT("BOOST"), 0.f, 1.f, Ship->Fuel > 0.f },
		{ TEXT("F"), TEXT("DASH"), M ? M->DashCooldownLeft : 0.f, St.DashCooldown, true },
		{ TEXT("E"), TEXT("EXTRACT"), 0.f, 1.f, Ship->Harvest.bValid },
		{ TEXT("R"), TEXT("RECALL"), FMath::Max(0.f, Ship->RecallReadyAt - Now), 60.f, true },
		{ TEXT("J"), TEXT("HYPERJUMP"), FMath::Max(0.f, Ship->JumpReadyAt - Now), St.HyperCooldown, St.Hyper > 0 },
	};
	const float BW = S(92), BH = S(52), Gap = S(8);
	const float Total = Abs.Num() * BW + (Abs.Num() - 1) * Gap;
	float X = W * 0.5f - Total * 0.5f;
	const float Y = H - BH - S(20);
	for (const FAb& A : Abs)
	{
		Box(X, Y, BW, BH, HPanel);
		const FLinearColor Col = !A.bAvail ? FLinearColor(0.35f, 0.35f, 0.4f) : A.Left > 0.f ? HGold : HCyan;
		if (A.Left > 0.f && A.Total > 0.f) Box(X, Y + BH * (1.f - A.Left / A.Total), BW, BH * A.Left / A.Total, FLinearColor(1, 1, 1, 0.08f));
		Frame(X, Y, BW, BH, Col * 0.7f);
		Text(A.Key, X + BW * 0.5f, Y + S(4), Col, 0.8f, true);
		Text(A.Left > 0.f ? FString::Printf(TEXT("%.0fs"), FMath::CeilToFloat(A.Left)) : FString(A.Name), X + BW * 0.5f, Y + S(30), Col, 0.6f, true, GEngine->GetSmallFont());
		X += BW + Gap;
	}
}

void AExoHUD::DrawPrompts(AExoShip* Ship)
{
	float Y = H - S(130);
	auto Prompt = [&](const FString& Str, const FLinearColor& Col)
	{
		const FVector2D Sz = TextSize(Str, 0.85f);
		Box(W * 0.5f - Sz.X * 0.5f - S(12), Y - S(4), Sz.X + S(24), Sz.Y + S(8), HPanel);
		Text(Str, W * 0.5f, Y, Col, 0.85f, true);
		Y -= S(34);
	};
	if (Ship->bDocked) Prompt(TEXT("DOCKED AT THE ARK  -  cargo banked, ship repaired.  [TAB] Hangar / upgrades"), HGreen);
	const FExoHarvestInfo& Hv = Ship->Harvest;
	if (Hv.bValid)
	{
		const FString Res = FString::Printf(TEXT("%s / %s"), ExoData::Res((EExoRes)Hv.ResA).Name, ExoData::Res((EExoRes)Hv.ResB).Name);
		if (Hv.bActive) Prompt(FString::Printf(TEXT("EXTRACTING from %s (%s)  -  deposits %d"), *Hv.Name, *Res, Hv.Stock), HGold);
		else Prompt(FString::Printf(TEXT("[E] Hold to extract from %s  (%s, %d left)"), *Hv.Name, *Res, Hv.Stock), HCyan);
	}
	if (Ship->bRecalling)
	{
		const float Left = FMath::Max(0.f, Ship->RecallEndAt - Ship->Now());
		Prompt(FString::Printf(TEXT("RECALLING TO THE ARK in %.1f  (taking damage cancels)"), Left), HPurple);
	}
	if (Ship->Stats.bGenesis)
		Prompt(bGenesisFound ? FString::Printf(TEXT("GENESIS SCANNER: habitable signal %s away"), *HudDist(FVector::Dist(Ship->GetActorLocation(), GenesisLoc))) : FString(TEXT("GENESIS SCANNER: no signal in range")), HGreen);
}

void AExoHUD::DrawFeed()
{
	AExoPlayerController* P = PC();
	if (!P) return;
	const float T = GetWorld()->GetRealTimeSeconds();
	float Y = S(200);
	for (const FExoFeedLine& L : P->Feed)
	{
		const float A = FMath::Clamp(9.f - (T - L.Time), 0.f, 1.f);
		FLinearColor C = L.Color;
		C.A = A;
		const FVector2D Sz = TextSize(L.Text, 0.75f);
		Box(S(14), Y - S(2), Sz.X + S(20), Sz.Y + S(4), FLinearColor(0, 0, 0, 0.45f * A));
		Text(L.Text, S(24), Y, C, 0.75f);
		Y += S(26);
	}
}

void AExoHUD::DrawDeath(AExoShip* Ship)
{
	Box(0, 0, W, H, FLinearColor(0.15f, 0.f, 0.f, 0.45f));
	Text(TEXT("SHIP DESTROYED"), W * 0.5f, H * 0.38f, HRed, 2.2f, true, GEngine->GetLargeFont());
	Text(TEXT("Your cargo was dropped. Your ship upgrades and banked vault are safe."), W * 0.5f, H * 0.38f + S(70), FLinearColor::White, 0.9f, true);
	const float Left = FMath::Max(0.f, Ship->RespawnAt - Ship->Now());
	Text(FString::Printf(TEXT("Respawning at the Ark in %.0f..."), FMath::CeilToFloat(Left)), W * 0.5f, H * 0.38f + S(105), HDim, 0.9f, true);
}

// ------------------------------------------------------------------------------------ hangar

int32 AExoHUD::HangarHitTest(const FVector2D& Pos) const
{
	for (const auto& B : HangarButtons) if (B.Key.IsInside(Pos)) return B.Value;
	return -1;
}

void AExoHUD::DrawHangar(AExoShip* Ship)
{
	Box(0, 0, W, H, FLinearColor(0, 0.01f, 0.03f, 0.82f));
	const float PW = FMath::Min(W - S(40), S(1500));
	const float X0 = W * 0.5f - PW * 0.5f;
	float Y0 = S(40);
	Text(TEXT("HANGAR  -  SHIP COMPONENTS"), X0, Y0, HCyan, 1.4f, false, GEngine->GetLargeFont());
	Text(Ship->bDocked ? TEXT("Docked: upgrades are paid from your Ark vault (cargo is banked automatically when you dock).")
		: TEXT("You can plan here anywhere, but upgrades can only be installed while docked at the Ark."),
		X0, Y0 + S(46), Ship->bDocked ? HGreen : HGold, 0.75f);

	// Close button
	const FBox2D Close(FVector2D(X0 + PW - S(120), Y0), FVector2D(X0 + PW, Y0 + S(36)));
	Box(Close.Min.X, Close.Min.Y, Close.GetSize().X, Close.GetSize().Y, FLinearColor(0.3f, 0.05f, 0.05f, 0.9f));
	Text(TEXT("CLOSE [TAB]"), Close.GetCenter().X, Close.Min.Y + S(8), FLinearColor::White, 0.75f, true);
	HangarButtons.Emplace(Close, -2);

	// Vault strip
	float Vx = X0;
	const float Vy = Y0 + S(78);
	Text(TEXT("VAULT:"), Vx, Vy, HDim, 0.75f);
	Vx += S(70);
	for (int32 i = 0; i < ExoNumRes; i++)
	{
		const FExoResInfo& RI = ExoData::Res((EExoRes)i);
		const FString Str = FString::Printf(TEXT("%s %d"), RI.Name, Ship->Vault.Get((EExoRes)i));
		Box(Vx, Vy + S(5), S(9), S(9), RI.Color);
		Text(Str, Vx + S(13), Vy, Ship->Vault.Get((EExoRes)i) > 0 ? FLinearColor::White : FLinearColor(0.4f, 0.4f, 0.45f), 0.65f, false, GEngine->GetSmallFont());
		Vx += TextSize(Str, 0.65f, GEngine->GetSmallFont()).X + S(28);
	}

	// Slot cards: 4 columns.
	const int32 Cols = 4;
	const float Gap = S(14);
	const float CW = (PW - Gap * (Cols - 1)) / Cols, CH = S(190);
	const float GridY = Vy + S(36);
	for (int32 i = 0; i < ExoNumSlots; i++)
	{
		const EExoSlot Slot = (EExoSlot)i;
		const FExoSlotInfo& Info = ExoData::Slot(Slot);
		const int32 Lv = Ship->Comp.IsValidIndex(i) ? Ship->Comp[i] : 0;
		const float X = X0 + (i % Cols) * (CW + Gap);
		const float Y = GridY + (i / Cols) * (CH + Gap);
		Box(X, Y, CW, CH, HPanel);
		Frame(X, Y, CW, CH, FLinearColor(0.56f, 0.89f, 1.f, 0.3f));
		Text(FString(Info.Name).ToUpper(), X + S(12), Y + S(8), HCyan, 0.85f);
		Text(Lv == 0 ? FString(TEXT("Stock")) : ExoData::MarkName(Lv), X + CW - S(12) - TextSize(Lv == 0 ? FString(TEXT("Stock")) : ExoData::MarkName(Lv), 0.8f).X, Y + S(8), ExoData::ClassColor(Lv * 6), 0.8f);
		// Level pips
		for (int32 p = 0; p < Info.Max; p++)
			Box(X + S(12) + p * S(18), Y + S(36), S(14), S(6), p < Lv ? HCyan : FLinearColor(1, 1, 1, 0.12f));
		Text(Info.Desc, X + S(12), Y + S(50), HDim, 0.6f, false, GEngine->GetSmallFont());

		if (Lv >= Info.Max)
		{
			Text(TEXT("MAXED"), X + CW * 0.5f, Y + CH - S(40), HGreen, 0.9f, true);
			continue;
		}
		const int32 Next = Lv + 1;
		const auto Cost = ExoData::UpgradeCost(Slot, Next);
		bool bCan = Ship->bDocked;
		float Cy = Y + S(78);
		Text(FString::Printf(TEXT("Next: %s  (Tier %d materials)"), *ExoData::MarkName(Next), ExoData::UpgradeTier(Slot, Next)), X + S(12), Cy, FLinearColor::White, 0.62f, false, GEngine->GetSmallFont());
		Cy += S(20);
		for (const auto& C : Cost)
		{
			const int32 Have = Ship->Vault.Get(C.Key);
			const bool bOk = Have >= C.Value;
			bCan &= bOk;
			const FExoResInfo& RI = ExoData::Res(C.Key);
			Box(X + S(12), Cy + S(4), S(9), S(9), RI.Color);
			Text(FString::Printf(TEXT("%s  %d / %d"), RI.Name, Have, C.Value), X + S(26), Cy, bOk ? HGreen : HRed, 0.62f, false, GEngine->GetSmallFont());
			Cy += S(17);
		}
		const FBox2D Btn(FVector2D(X + S(12), Y + CH - S(42)), FVector2D(X + CW - S(12), Y + CH - S(10)));
		Box(Btn.Min.X, Btn.Min.Y, Btn.GetSize().X, Btn.GetSize().Y, bCan ? FLinearColor(0.1f, 0.45f, 0.25f, 0.95f) : FLinearColor(0.2f, 0.2f, 0.25f, 0.9f));
		Text(bCan ? TEXT("UPGRADE") : (Ship->bDocked ? TEXT("NEED MATERIALS") : TEXT("DOCK TO INSTALL")), Btn.GetCenter().X, Btn.Min.Y + S(7), FLinearColor::White, 0.75f, true);
		HangarButtons.Emplace(Btn, i);
	}

	// Ship summary
	const FExoShipStats& St = Ship->Stats;
	const float SumY = GridY + ((ExoNumSlots + Cols - 1) / Cols) * (CH + Gap);
	Text(FString::Printf(TEXT("%s (class %d)   Hull %d  Armor %d%%  Shield %d  Speed %d  Guns %dx%d dmg  Missiles %d  Cargo %d  Plating %d  Radar %s  Hyperdrive %s"),
		*HudClassName(Ship->ShipClass), Ship->ShipClass, FMath::RoundToInt(St.MaxHull), FMath::RoundToInt(St.Armor * 100.f), FMath::RoundToInt(St.MaxShield),
		FMath::RoundToInt(St.MaxSpeed / 10.f), St.Guns, FMath::RoundToInt(St.Damage), St.MissileCount, St.Cargo, St.Hazard, *HudDist(St.Radar),
		St.Hyper > 0 ? *HudDist(St.HyperRange) : TEXT("none")), X0, SumY, ExoData::ClassColor(Ship->ShipClass), 0.7f);
}

// ------------------------------------------------------------------------------------ galaxy map

void AExoHUD::DrawMap(AExoShip* Ship, AExoUniverse* U)
{
	AExoPlayerController* P = PC();
	const float Zoom = P ? P->MapZoom : 1.f;
	Box(0, 0, W, H, FLinearColor(0.f, 0.005f, 0.02f, 0.94f));
	const FVector Me = Ship->GetActorLocation();
	const FVector2D C(W * 0.5f, H * 0.5f);
	const double UnitsPerPx = 800000.0 / (H * 0.45) / Zoom;
	auto ToMap = [&](const FVector& L) { return C + FVector2D((L.Y - Me.Y), -(L.X - Me.X)) / UnitsPerPx; };

	// Zones
	for (const FExoZone& Z : ExoData::Zones())
	{
		if (Z.OuterRadius > 1e10) continue;
		const FVector2D O = ToMap(FVector::ZeroVector);
		FLinearColor Col = Z.Tint * 2.f;
		Col.A = 0.9f;
		Circle(O, Z.OuterRadius / UnitsPerPx, Col, 128, 2.f);
		Text(FString::Printf(TEXT("%s - %s"), Z.Name, Z.Sub), O.X, O.Y - Z.OuterRadius / UnitsPerPx - S(18), Col, 0.65f, true, GEngine->GetSmallFont());
	}

	// Bodies around you (generated on demand, same as the world).
	if (U)
	{
		const FIntPoint Mine = ExoWorldGen::SectorOf(Me);
		const int32 Reach = FMath::Clamp(FMath::CeilToInt((H * 0.5 * UnitsPerPx) / ExoData::SectorSize), 1, 10);
		for (int32 X = -Reach; X <= Reach; X++)
			for (int32 Y = -Reach; Y <= Reach; Y++)
			{
				TSharedPtr<FExoSectorData> D = U->GetSector(FIntPoint(Mine.X + X, Mine.Y + Y));
				if (!D) continue;
				for (const FExoBodyData& B : D->Bodies)
				{
					const FVector2D Pt = ToMap(B.Location);
					const FLinearColor Col = B.bHabitable ? HGreen : B.Type == EExoBody::BlackHole ? HPurple : B.Type == EExoBody::Star ? HGold : B.C1;
					const float Sz = FMath::Max(S(3), (float)(B.Radius / UnitsPerPx));
					Box(Pt.X - Sz * 0.5f, Pt.Y - Sz * 0.5f, Sz, Sz, Col);
					if (Zoom >= 2.f) Text(B.Name, Pt.X, Pt.Y + Sz, Col * 0.8f, 0.55f, true, GEngine->GetSmallFont());
				}
				for (const FExoSiteData& Site : D->Sites)
				{
					const FVector2D Pt = ToMap(Site.Location);
					Diamond(Pt, S(3), HGold, 1.f);
				}
			}
		for (const FExoDiscovery& Dsc : U->Discoveries)
		{
			const FVector2D Pt = ToMap(Dsc.Location);
			Diamond(Pt, S(9), HGreen, 2.f);
			Text(FString::Printf(TEXT("%s (found by %s)"), *Dsc.Name, *Dsc.By), Pt.X, Pt.Y + S(10), HGreen, 0.7f, true);
		}
	}
	if (bGenesisFound)
	{
		const FVector2D Pt = ToMap(GenesisLoc);
		Circle(Pt, S(12), HGreen, 24, 2.f);
		Text(TEXT("GENESIS SIGNAL"), Pt.X, Pt.Y + S(14), HGreen, 0.7f, true);
	}

	// Ark & other pilots
	const FVector2D Ark = ToMap(FVector::ZeroVector);
	Diamond(Ark, S(8), HGreen, 2.f);
	Text(TEXT("ARK"), Ark.X, Ark.Y + S(10), HGreen, 0.7f, true);
	for (TActorIterator<AExoShip> It(GetWorld()); It; ++It)
	{
		if (*It == Ship) continue;
		const FVector2D Pt = ToMap(It->GetActorLocation());
		Box(Pt.X - S(3), Pt.Y - S(3), S(6), S(6), FLinearColor(1.f, 0.6f, 0.3f));
		Text(It->PilotName, Pt.X, Pt.Y + S(6), FLinearColor(1.f, 0.6f, 0.3f), 0.6f, true, GEngine->GetSmallFont());
	}
	// Me (arrow)
	const float Yaw = FMath::DegreesToRadians(Ship->GetAimRotation().Yaw);
	const FVector2D F(FMath::Sin(Yaw), -FMath::Cos(Yaw));
	const FVector2D Rt(-F.Y, F.X);
	const FVector2D Tip = C + F * S(12), L = C - F * S(7) + Rt * S(7), R = C - F * S(7) - Rt * S(7);
	DrawLine(Tip.X, Tip.Y, L.X, L.Y, FLinearColor::White, 2.f);
	DrawLine(Tip.X, Tip.Y, R.X, R.Y, FLinearColor::White, 2.f);
	DrawLine(L.X, L.Y, R.X, R.Y, FLinearColor::White, 2.f);
	if (Ship->Stats.Hyper > 0) Circle(C, Ship->Stats.HyperRange / UnitsPerPx, HPurple * 0.7f, 64, 1.f);

	Text(TEXT("GALAXY MAP"), S(30), S(24), HCyan, 1.3f, false, GEngine->GetLargeFont());
	Text(TEXT("Mouse wheel: zoom   M / ESC: close   Purple ring: hyperjump range   Green: habitable worlds"), S(30), S(70), HDim, 0.7f);
	Text(FString::Printf(TEXT("Scale: %s per 100 px"), *HudDist(UnitsPerPx * 100.0 * Ui)), S(30), H - S(40), HDim, 0.7f);
}

// ------------------------------------------------------------------------------------ help

void AExoHUD::DrawHelp()
{
	const float PW = S(760), PH = S(560);
	const float X = W * 0.5f - PW * 0.5f, Y = H * 0.5f - PH * 0.5f;
	Box(X, Y, PW, PH, FLinearColor(0.01f, 0.02f, 0.05f, 0.93f));
	Frame(X, Y, PW, PH, HCyan * 0.6f);
	Text(TEXT("EXODUS - FLIGHT MANUAL"), X + S(24), Y + S(16), HCyan, 1.2f, false, GEngine->GetLargeFont());
	const TCHAR* Lines[] = {
		TEXT("Earth is dying. Find a habitable world - they only exist in the deep Tier IV+ regions."),
		TEXT(""),
		TEXT("W A S D      fly (forward is where you look)        SPACE / CTRL   up / down"),
		TEXT("MOUSE         aim                                  SHIFT          boost (burns fuel)"),
		TEXT("LMB           blasters (also mines asteroids)       RMB            homing missiles"),
		TEXT("F             dash                                 E (hold)       extract from planets / stars"),
		TEXT("R             recall to the Ark                    J              hyperjump (needs hyperdrive)"),
		TEXT("TAB           hangar / upgrades                    M              galaxy map"),
		TEXT("WHEEL         camera zoom                           F1 / H         this help"),
		TEXT(""),
		TEXT("Shoot asteroids to break them into ore. Fly over loot to collect it."),
		TEXT("Dock at the Ark (fly into its ring) to bank cargo, repair and upgrade."),
		TEXT("Dying drops your cargo for others to loot. Upgrades and your vault are never lost."),
		TEXT("Outside the safe zone other pilots can attack you. Further out = rarer loot, deadlier space."),
		TEXT("Radiation, stellar heat and black holes need Hazard Plating. Ancient ruins hide caches."),
		TEXT("Build a Mk VI Scanner Array to unlock the Genesis Scanner - it points to habitable worlds."),
	};
	float Ly = Y + S(70);
	for (const TCHAR* L : Lines) { Text(L, X + S(24), Ly, FLinearColor::White, 0.72f, false, GEngine->GetSmallFont()); Ly += S(28); }
}
