#include "ExoUniverse.h"
#include "Exodus.h"
#include "ExoData.h"
#include "ExoSector.h"
#include "ExoShip.h"
#include "ExoNPC.h"
#include "ExoLoot.h"
#include "ExoFx.h"
#include "ExoVisuals.h"
#include "ExoGameMode.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/World.h"

AExoUniverse::AExoUniverse()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-35.f, 40.f, 0.f));
	Sun->SetLightColor(FLinearColor(1.f, 0.95f, 0.88f));

	Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(Root);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetRelativeRotation(FRotator(30.f, -140.f, 0.f));
	Fill->SetCastShadows(false);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
}

AExoUniverse* AExoUniverse::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) return nullptr;
	for (TActorIterator<AExoUniverse> It(World); It; ++It) return *It;
	return nullptr;
}

void AExoUniverse::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AExoUniverse, Seed);
	DOREPLIFETIME(AExoUniverse, DepletedAsteroids);
	DOREPLIFETIME(AExoUniverse, ActiveSites);
	DOREPLIFETIME(AExoUniverse, Discoveries);
}

double AExoUniverse::ServerTime() const
{
	const UWorld* W = GetWorld();
	if (!W) return 0;
	if (const AGameStateBase* GS = W->GetGameState()) return GS->GetServerWorldTimeSeconds();
	return W->GetTimeSeconds();
}

void AExoUniverse::BeginPlay()
{
	Super::BeginPlay();
	ExoVis::GlowStrength = GlowStrength;

	Sun->SetIntensity(SunIntensity);
	Fill->SetIntensity(FillIntensity);

	FPostProcessSettings& PP = PostProcess->Settings;
	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = ExposureBias;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = 1.2f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.45f;

	BuildStation();
	if (GetNetMode() != NM_DedicatedServer) BuildStarfield();
}

void AExoUniverse::EndPlay(const EEndPlayReason::Type Reason)
{
	for (auto& KV : LoadedSectors) if (KV.Value) KV.Value->Destroy();
	LoadedSectors.Empty();
	Super::EndPlay(Reason);
}

// --------------------------------------------------------------------------- sectors

TSharedPtr<FExoSectorData> AExoUniverse::GetSector(FIntPoint Key)
{
	if (TSharedPtr<FExoSectorData>* Found = SectorCache.Find(Key)) return *Found;
	TSharedPtr<FExoSectorData> Data = ExoWorldGen::Generate(Seed, Key);
	if (SectorCache.Num() > 6000) SectorCache.Empty(); // crude cap; regenerated on demand
	SectorCache.Add(Key, Data);
	return Data;
}

void AExoUniverse::ForEachBodyNear(const FVector& P, TFunctionRef<void(const FExoBodyData&)> Fn)
{
	const FIntPoint C = ExoWorldGen::SectorOf(P);
	for (int32 DX = -1; DX <= 1; DX++)
		for (int32 DY = -1; DY <= 1; DY++)
			for (const FExoBodyData& B : GetSector(FIntPoint(C.X + DX, C.Y + DY))->Bodies) Fn(B);
}

void AExoUniverse::ForEachSiteNear(const FVector& P, TFunctionRef<void(const FExoSiteData&, int32, FIntPoint)> Fn)
{
	const FIntPoint C = ExoWorldGen::SectorOf(P);
	for (int32 DX = -1; DX <= 1; DX++)
		for (int32 DY = -1; DY <= 1; DY++)
		{
			const FIntPoint K(C.X + DX, C.Y + DY);
			TSharedPtr<FExoSectorData> S = GetSector(K);
			for (int32 i = 0; i < S->Sites.Num(); i++) Fn(S->Sites[i], i, K);
		}
}

AExoSector* AExoUniverse::FindLoadedSector(FIntPoint Key) const
{
	const TObjectPtr<AExoSector>* Found = LoadedSectors.Find(Key);
	return Found ? Found->Get() : nullptr;
}

bool AExoUniverse::IsSiteActive(FIntPoint Key, int32 Index) const
{
	return ActiveSites.Contains(FExoThingId(Key.X, Key.Y, Index));
}

bool AExoUniverse::GetLocalViewPoint(FVector& OutLoc) const
{
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController()) return false;
	if (PC->PlayerCameraManager) { OutLoc = PC->PlayerCameraManager->GetCameraLocation(); return true; }
	if (APawn* P = PC->GetPawn()) { OutLoc = P->GetActorLocation(); return true; }
	return false;
}

void AExoUniverse::StreamSectors()
{
	TArray<FVector> Interest;
	if (HasAuthority())
	{
		// The server needs collision wherever any ship is.
		for (TActorIterator<AExoShip> It(GetWorld()); It; ++It) Interest.Add(It->GetActorLocation());
	}
	FVector Local;
	if (GetLocalViewPoint(Local)) Interest.Add(Local);
	if (Interest.Num() == 0) return;

	TSet<FIntPoint> Wanted;
	const int32 R = 2;
	for (const FVector& P : Interest)
	{
		const FIntPoint C = ExoWorldGen::SectorOf(P);
		for (int32 DX = -R; DX <= R; DX++)
			for (int32 DY = -R; DY <= R; DY++) Wanted.Add(FIntPoint(C.X + DX, C.Y + DY));
	}

	// Unload sectors nobody is near any more.
	TArray<FIntPoint> ToRemove;
	for (auto& KV : LoadedSectors) if (!Wanted.Contains(KV.Key)) ToRemove.Add(KV.Key);
	for (const FIntPoint& K : ToRemove)
	{
		if (AExoSector* S = LoadedSectors.FindRef(K)) S->Destroy();
		LoadedSectors.Remove(K);
	}

	// Load new sectors (a few per call to avoid hitches).
	int32 Budget = 6;
	for (const FIntPoint& K : Wanted)
	{
		if (LoadedSectors.Contains(K)) continue;
		if (Budget-- <= 0) break;
		TSharedPtr<FExoSectorData> Data = GetSector(K);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AExoSector* Sector = GetWorld()->SpawnActor<AExoSector>(AExoSector::StaticClass(), FTransform(ExoWorldGen::SectorCenter(K)), Params);
		if (!Sector) continue;
		Sector->Build(Data, this);
		LoadedSectors.Add(K, Sector);
		for (const FExoThingId& D : DepletedAsteroids)
			if (D.SX == K.X && D.SY == K.Y) Sector->SetAsteroidHidden(D.Index, true);
		for (int32 i = 0; i < Data->Sites.Num(); i++) Sector->SetSiteActive(i, IsSiteActive(K, i));
	}
}

void AExoUniverse::ApplyDepletionToLoadedSectors()
{
	for (auto& KV : LoadedSectors)
	{
		AExoSector* S = KV.Value;
		if (!S || !S->Data.IsValid()) continue;
		for (int32 i = 0; i < S->Data->Asteroids.Num(); i++)
			S->SetAsteroidHidden(i, DepletedAsteroids.Contains(FExoThingId(KV.Key.X, KV.Key.Y, i)));
		for (int32 i = 0; i < S->Data->Sites.Num(); i++) S->SetSiteActive(i, IsSiteActive(KV.Key, i));
	}
}

void AExoUniverse::OnRep_Depleted() { ApplyDepletionToLoadedSectors(); }
void AExoUniverse::OnRep_Sites() { ApplyDepletionToLoadedSectors(); }

// --------------------------------------------------------------------------- tick

void AExoUniverse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StreamTimer -= DeltaSeconds;
	if (StreamTimer <= 0.f)
	{
		StreamTimer = 0.4f;
		StreamSectors();
	}

	if (HasAuthority())
	{
		SiteTimer -= DeltaSeconds;
		if (SiteTimer <= 0.f)
		{
			SiteTimer = 1.f;
			ServerUpdateSites();
			ServerRespawnAsteroids();
		}
	}

	if (StationRing) StationRing->AddLocalRotation(FRotator(0.f, 4.f * DeltaSeconds, 0.f));
	if (GetNetMode() != NM_DedicatedServer) UpdateLocalAmbience(DeltaSeconds);
}

void AExoUniverse::UpdateLocalAmbience(float DeltaSeconds)
{
	FVector View;
	if (!GetLocalViewPoint(View)) return;
	if (Starfield) Starfield->SetWorldLocation(View);

	// Tint the fill light towards the current region's colour, blending near borders.
	const double R = FVector2D(View.X, View.Y).Size();
	const FExoZone& Z = ExoData::ZoneForRadius(R);
	FLinearColor Target = Z.Tint * 2.5f;
	Target.A = 1.f;
	const FLinearColor Cur = Fill->GetLightColor();
	Fill->SetLightColor(FMath::Lerp(Cur, Target, FMath::Min(1.f, DeltaSeconds * 0.8f)));

	AmbienceTime += DeltaSeconds;
	for (int32 i = 0; i < StationLights.Num(); i++)
	{
		const bool bOn = ((int32)(AmbienceTime * 2.f) + i) % 2 == 0;
		ExoVis::SetPartColor(StationLights[i], bOn ? FLinearColor(0.4f, 1.f, 0.6f) : FLinearColor(0.05f, 0.2f, 0.1f), true);
	}
}

// --------------------------------------------------------------------------- server gameplay

void AExoUniverse::DamageAsteroid(FIntPoint Key, int32 Index, float Damage, AExoShip* Shooter)
{
	if (!HasAuthority()) return;
	TSharedPtr<FExoSectorData> S = GetSector(Key);
	if (!S->Asteroids.IsValidIndex(Index)) return;
	const FExoThingId Id(Key.X, Key.Y, Index);
	if (DepletedAsteroids.Contains(Id)) return;
	const FExoAsteroidData& A = S->Asteroids[Index];
	float& Hp = AsteroidHp.FindOrAdd(Id, A.MaxHp);
	Hp -= Damage;
	if (Hp > 0.f) return;

	AsteroidHp.Remove(Id);
	DepletedAsteroids.Add(Id);
	AsteroidRespawnAt.Add(Id, ServerTime() + 120.0);
	ApplyDepletionToLoadedSectors();
	const FLinearColor Col = ExoData::Res(A.Res).Color;
	MulticastFx(A.Location, A.Radius, Col, EExoFx::RockBurst);

	// Ore chunks fly out and magnet towards nearby ships.
	const float Yield = Shooter ? Shooter->Stats.YieldMult : 1.f;
	const int32 Amount = FMath::Max(1, FMath::RoundToInt((A.Radius / 50.f) * Yield));
	const int32 Pieces = FMath::Min(4, 1 + Amount / 6);
	int32 Left = Amount;
	for (int32 i = 0; i < Pieces && Left > 0; i++)
	{
		const int32 N = (i == Pieces - 1) ? Left : FMath::CeilToInt((float)Amount / Pieces);
		Left -= N;
		FExoInventory Items;
		Items.Add(A.Res, N);
		AExoLoot::SpawnLoot(GetWorld(), A.Location, Items, EExoLootKind::Ore, 50.f, FMath::VRand() * FMath::FRandRange(600.f, 1500.f));
	}
	if (Shooter) Shooter->GainXp(Amount * (1 + ExoData::Res(A.Res).Tier));
}

void AExoUniverse::ServerRespawnAsteroids()
{
	const double Now = ServerTime();
	TArray<FExoThingId> Ready;
	for (const auto& KV : AsteroidRespawnAt) if (Now >= KV.Value) Ready.Add(KV.Key);
	if (Ready.Num() == 0) return;
	for (const FExoThingId& Id : Ready)
	{
		AsteroidRespawnAt.Remove(Id);
		DepletedAsteroids.Remove(Id);
	}
	ApplyDepletionToLoadedSectors();
}

int32 AExoUniverse::GetBodyStock(const FExoBodyData& Body)
{
	const int32 MaxStock = 50 + 20 * ExoData::ZoneAt(Body.Location).Tier;
	const double Now = ServerTime();
	FVector2D& St = BodyStock.FindOrAdd(Body.Id, FVector2D((double)MaxStock, Now));
	St.X = FMath::Min((double)MaxStock, St.X + (Now - St.Y) / 4.0);
	St.Y = Now;
	return FMath::FloorToInt(St.X);
}

int32 AExoUniverse::TakeBodyStock(const FExoBodyData& Body, int32 Want)
{
	const int32 Have = GetBodyStock(Body);
	const int32 Take = FMath::Min(Have, Want);
	BodyStock[Body.Id].X -= Take;
	return Take;
}

bool AExoUniverse::RegisterDiscovery(const FExoBodyData& Body, const FString& By)
{
	for (const FExoDiscovery& D : Discoveries) if (D.BodyId == Body.Id) return false;
	FExoDiscovery D;
	D.Name = Body.Name; D.By = By; D.Location = Body.Location; D.BodyId = Body.Id;
	Discoveries.Add(D);
	return true;
}

// Ruins and wrecks wake up when a ship comes close: loot caches + guardians.
void AExoUniverse::ServerUpdateSites()
{
	const double Now = ServerTime();
	TArray<FExoThingId> Expired;
	for (const auto& KV : SiteResetAt) if (Now >= KV.Value) Expired.Add(KV.Key);
	for (const FExoThingId& Id : Expired) { SiteResetAt.Remove(Id); ActiveSites.Remove(Id); }
	if (Expired.Num()) ApplyDepletionToLoadedSectors();

	for (TActorIterator<AExoShip> It(GetWorld()); It; ++It)
	{
		AExoShip* Ship = *It;
		if (Ship->IsDead()) continue;
		const FVector P = Ship->GetActorLocation();
		ForEachSiteNear(P, [this, Ship, P, Now](const FExoSiteData& Site, int32 Index, FIntPoint Key)
		{
			if (FVector::Dist(P, Site.Location) > 9000.f) return;
			const FExoThingId Id(Key.X, Key.Y, Index);
			if (ActiveSites.Contains(Id)) return;
			ActiveSites.Add(Id);
			SiteResetAt.Add(Id, Now + 360.0);
			FRandomStream Rng(FMath::Rand());
			if (Site.Type == EExoSite::Ruin)
			{
				const int32 Caches = 1 + Site.Size;
				for (int32 i = 0; i < Caches; i++)
				{
					FExoInventory Items;
					ExoData::RollLoot(Rng, FMath::Min(5, Site.Tier + 1), 6 + Site.Tier * 3, Items);
					const FVector Off = FMath::VRand() * FMath::FRandRange(500.f, 1800.f);
					AExoLoot::SpawnLoot(GetWorld(), Site.Location + Off, Items, EExoLootKind::Cache, 360.f, FVector::ZeroVector);
				}
				const int32 Guards = 1 + Site.Tier / 2 + (Site.Size > 1 ? 1 : 0);
				for (int32 i = 0; i < Guards; i++)
				{
					const float A = (float)i / Guards * 2.f * PI;
					AExoNPC::SpawnNpc(GetWorld(), EExoNpc::Sentinel, Site.Location + FVector(FMath::Cos(A), FMath::Sin(A), 0.2f) * 3500.f, Site.Tier);
				}
				Ship->GainXp(60 * Site.Tier);
				Ship->Notify(TEXT("Ancient ruins detected! Sentinels are waking up - grab the caches."), FLinearColor(1.f, 0.83f, 0.31f));
			}
			else
			{
				FExoInventory Items;
				ExoData::RollLoot(Rng, Site.Tier, 5 + Site.Tier * 2, Items);
				AExoLoot::SpawnLoot(GetWorld(), Site.Location, Items, EExoLootKind::Cache, 360.f, FVector::ZeroVector);
				Ship->GainXp(30 * Site.Tier);
				Ship->Notify(TEXT("Derelict wreck found - salvage cache exposed."), FLinearColor(1.f, 0.83f, 0.31f));
			}
		});
	}
	ApplyDepletionToLoadedSectors();
}

// --------------------------------------------------------------------------- fx

void AExoUniverse::MulticastFx_Implementation(FVector_NetQuantize Location, float Size, FLinearColor Color, EExoFx Kind)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	FVector View;
	if (GetLocalViewPoint(View) && FVector::Dist(View, Location) > ExoData::ViewRadius * 1.5) return;
	SpawnLocalFx(GetWorld(), Location, Size, Color, Kind);
}

void AExoUniverse::SpawnLocalFx(UWorld* World, const FVector& Location, float Size, const FLinearColor& Color, EExoFx Kind)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer) return;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AExoFx* Fx = World->SpawnActor<AExoFx>(AExoFx::StaticClass(), FTransform(Location), Params)) Fx->Init(Size, Color, Kind);
}

// --------------------------------------------------------------------------- visuals

void AExoUniverse::BuildStation()
{
	// The Ark: a rotating ring station at the origin. Purely visual - ships fly through it to dock.
	StationRing = NewObject<USceneComponent>(this, TEXT("StationRing"));
	StationRing->SetupAttachment(Root);
	StationRing->RegisterComponent();

	const FLinearColor Hull(0.32f, 0.38f, 0.46f), Dark(0.12f, 0.15f, 0.2f), Cyan(0.4f, 0.85f, 1.f);
	const int32 Segments = 28;
	const float R = 1600.f;
	for (int32 i = 0; i < Segments; i++)
	{
		const float A = (float)i / Segments * 360.f;
		const FVector P = FRotator(0, A, 0).RotateVector(FVector(R, 0, 0));
		ExoVis::AddPart(this, StationRing, EExoShape::Cube, P, FRotator(0, A, 0), FVector(1.6f, 3.8f, 1.2f), Hull);
		if (i % 4 == 0)
		{
			ExoVis::AddPart(this, StationRing, EExoShape::Cube, P * 1.08f, FRotator(0, A, 0), FVector(1.2f, 1.2f, 2.6f), Dark);
			StationLights.Add(ExoVis::AddPart(this, StationRing, EExoShape::Sphere, P * 1.08f + FVector(0, 0, 160), FRotator::ZeroRotator, FVector(0.6f), FLinearColor::Green, true));
		}
	}
	for (int32 i = 0; i < 6; i++)
	{
		const float A = i * 60.f;
		ExoVis::AddPart(this, StationRing, EExoShape::Cube, FRotator(0, A, 0).RotateVector(FVector(R * 0.5f, 0, 0)), FRotator(0, A, 0), FVector(R / 100.f, 0.5f, 0.4f), Dark);
	}
	ExoVis::AddPart(this, StationRing, EExoShape::Sphere, FVector::ZeroVector, FRotator::ZeroRotator, FVector(8.f), Hull);
	ExoVis::AddPart(this, StationRing, EExoShape::Cylinder, FVector::ZeroVector, FRotator::ZeroRotator, FVector(10.f, 10.f, 1.2f), Cyan, true);
	ExoVis::AddPart(this, StationRing, EExoShape::Cylinder, FVector(0, 0, 700), FRotator::ZeroRotator, FVector(1.5f, 1.5f, 10.f), Dark);
	ExoVis::AddPart(this, StationRing, EExoShape::Sphere, FVector(0, 0, 1250), FRotator::ZeroRotator, FVector(1.2f), Cyan, true);
}

void AExoUniverse::BuildStarfield()
{
	Starfield = NewObject<UInstancedStaticMeshComponent>(this, TEXT("Starfield"));
	Starfield->SetupAttachment(Root);
	Starfield->SetUsingAbsoluteLocation(true);
	Starfield->SetUsingAbsoluteRotation(true);
	Starfield->SetStaticMesh(ExoVis::Mesh(EExoShape::Sphere));
	Starfield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Starfield->SetCastShadow(false);
	Starfield->SetGenerateOverlapEvents(false);
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(ExoVis::GlowMaterial(), Starfield);
	MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.9f, 0.95f, 1.f) * (ExoVis::GlowMaterial() != ExoVis::BaseMaterial() ? GlowStrength * 0.5f : 1.f));
	Starfield->SetMaterial(0, MID);
	Starfield->RegisterComponent();

	FRandomStream R(1234);
	const float Shell = 3000000.f;
	for (int32 i = 0; i < StarfieldCount; i++)
	{
		FVector Dir = R.VRand();
		Dir.Z *= 0.6f; // a little denser along the galactic plane
		Dir.Normalize();
		const float S = 20.f + R.FRand() * R.FRand() * 90.f;
		Starfield->AddInstance(FTransform(FRotator::ZeroRotator, Dir * Shell, FVector(S)));
	}
	Starfield->SetBoundsScale(1.f);
}
