#include "ExoGameMode.h"
#include "Exodus.h"
#include "ExoData.h"
#include "ExoShip.h"
#include "ExoNPC.h"
#include "ExoUniverse.h"
#include "ExoSaveGame.h"
#include "ExoPlayerController.h"
#include "ExoHUD.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "TimerManager.h"

AExoGameMode::AExoGameMode()
{
	DefaultPawnClass = AExoShip::StaticClass();
	PlayerControllerClass = AExoPlayerController::StaticClass();
	HUDClass = AExoHUD::StaticClass();
	bStartPlayersAsSpectators = false;
}

void AExoGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	if (UGameplayStatics::DoesSaveGameExist(UExoSaveGame::SlotName(), 0))
		Save = Cast<UExoSaveGame>(UGameplayStatics::LoadGameFromSlot(UExoSaveGame::SlotName(), 0));
	if (!Save) Save = Cast<UExoSaveGame>(UGameplayStatics::CreateSaveGameObject(UExoSaveGame::StaticClass()));

	// ?Seed=123 on the command line / open URL overrides everything.
	const int32 OptSeed = UGameplayStatics::GetIntOption(Options, TEXT("Seed"), 0);
	if (OptSeed != 0 && OptSeed != Save->Seed) { Save->Seed = OptSeed; Save->Discoveries.Reset(); }
	if (Save->Seed == 0) Save->Seed = UniverseSeed != 0 ? UniverseSeed : FMath::RandRange(1, 2000000000);
	UE_LOG(LogExodus, Log, TEXT("Universe seed %d, %d pilots on record"), Save->Seed, Save->Profiles.Num());
}

void AExoGameMode::InitGameState()
{
	Super::InitGameState();
	if (AExoUniverse::Get(this)) return;
	const FTransform T = FTransform::Identity;
	AExoUniverse* U = GetWorld()->SpawnActorDeferred<AExoUniverse>(AExoUniverse::StaticClass(), T);
	if (U)
	{
		U->Seed = Save->Seed;
		U->Discoveries = Save->Discoveries;
		U->FinishSpawning(T);
	}
}

void AExoGameMode::StartPlay()
{
	Super::StartPlay();
	GetWorldTimerManager().SetTimer(SaveTimer, this, &AExoGameMode::SaveAll, FMath::Max(5.f, AutosaveInterval), true);
	GetWorldTimerManager().SetTimer(DirectorTimer, this, &AExoGameMode::Director, 1.2f, true);
}

FString AExoGameMode::PilotKey(AController* C) const
{
	FString Name = C && C->PlayerState ? C->PlayerState->GetPlayerName() : FString();
	Name.TrimStartAndEndInline();
	return Name.IsEmpty() ? TEXT("Pilot") : Name;
}

void AExoGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsPendingKillPending()) return;
	const float A = FMath::FRand() * 2.f * PI;
	const FVector P(FMath::Cos(A) * 4200.f, FMath::Sin(A) * 4200.f, FMath::FRandRange(-300.f, 300.f));
	// Face away from the Ark, out toward the asteroid fields.
	RestartPlayerAtTransform(NewPlayer, FTransform(FRotator(0.f, FMath::RadiansToDegrees(A), 0.f), P));
}

void AExoGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	AExoShip* Ship = NewPlayer ? Cast<AExoShip>(NewPlayer->GetPawn()) : nullptr;
	if (!Ship) return;
	const FString Key = PilotKey(NewPlayer);
	Ship->PilotName = Key;
	if (const FExoProfile* P = Save->Profiles.Find(Key))
	{
		Ship->LoadProfile(*P);
		Ship->Notify(FString::Printf(TEXT("Welcome back, %s. Your ship and vault were restored."), *Key));
	}
	else
	{
		Ship->LoadProfile(FExoProfile());
		Ship->Notify(FString::Printf(TEXT("Welcome, %s. Earth is dying - find humanity a new home."), *Key), FLinearColor(0.49f, 1.f, 0.61f));
		Ship->Notify(TEXT("Mine asteroids (shoot them), dock at the Ark to bank, press TAB to upgrade. F1 for controls."));
	}
	Broadcast(this, FString::Printf(TEXT("%s launched from the Ark."), *Key), FLinearColor(0.7f, 0.75f, 0.8f));
}

void AExoGameMode::StoreProfile(AExoShip* Ship)
{
	if (!Ship || !Save || Ship->PilotName.IsEmpty()) return;
	Save->Profiles.Add(Ship->PilotName, Ship->MakeProfile());
}

void AExoGameMode::SaveAll()
{
	if (!Save) return;
	for (TActorIterator<AExoShip> It(GetWorld()); It; ++It) StoreProfile(*It);
	if (AExoUniverse* U = AExoUniverse::Get(this)) Save->Discoveries = U->Discoveries;
	UGameplayStatics::SaveGameToSlot(Save, UExoSaveGame::SlotName(), 0);
}

void AExoGameMode::Logout(AController* Exiting)
{
	if (Exiting) StoreProfile(Cast<AExoShip>(Exiting->GetPawn()));
	if (Exiting && Exiting->GetPawn())
	{
		const FString Name = Cast<AExoShip>(Exiting->GetPawn()) ? Cast<AExoShip>(Exiting->GetPawn())->PilotName : FString();
		if (!Name.IsEmpty()) Broadcast(this, FString::Printf(TEXT("%s left the sector."), *Name), FLinearColor(0.7f, 0.75f, 0.8f));
	}
	if (Save) UGameplayStatics::SaveGameToSlot(Save, UExoSaveGame::SlotName(), 0);
	Super::Logout(Exiting);
}

void AExoGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveAll();
	Super::EndPlay(Reason);
}

void AExoGameMode::Broadcast(const UObject* WorldContext, const FString& Text, const FLinearColor& Color)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W) return;
	for (FConstPlayerControllerIterator It = W->GetPlayerControllerIterator(); It; ++It)
		if (AExoPlayerController* PC = Cast<AExoPlayerController>(It->Get())) PC->ClientFeed(Text, Color);
}

void AExoGameMode::SaveNow(const UObject* WorldContext)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (AExoGameMode* GM = W ? W->GetAuthGameMode<AExoGameMode>() : nullptr) GM->SaveAll();
}

// Keeps a handful of enemies around every pilot outside the safe zone. More, and nastier, the deeper you go.
void AExoGameMode::Director()
{
	UWorld* W = GetWorld();
	TArray<AExoShip*> Ships;
	for (TActorIterator<AExoShip> It(W); It; ++It) if (!It->IsDead()) Ships.Add(*It);
	TArray<AExoNPC*> Npcs;
	for (TActorIterator<AExoNPC> It(W); It; ++It) Npcs.Add(*It);

	// Despawn enemies nobody is near.
	for (AExoNPC* N : Npcs)
	{
		bool bNear = false;
		for (AExoShip* S : Ships) if (FVector::DistSquared(S->GetActorLocation(), N->GetActorLocation()) < FMath::Square(90000.0)) { bNear = true; break; }
		if (!bNear) N->Destroy();
	}

	for (AExoShip* S : Ships)
	{
		const FVector P = S->GetActorLocation();
		const FExoZone& Zone = ExoData::ZoneAt(P);
		if (Zone.bSafe) continue;
		int32 Cap = FMath::RoundToInt((1 + Zone.Tier + (Zone.Tier >= 3 ? 1 : 0)) * EnemyDensity);
		int32 Near = 0;
		for (AExoNPC* N : Npcs) if (IsValid(N) && N->Type != EExoNpc::Sentinel && FVector::DistSquared(N->GetActorLocation(), P) < FMath::Square(45000.0)) Near++;
		if (Near >= Cap || FMath::FRand() > 0.5f) continue;

		for (int32 Try = 0; Try < 6; Try++)
		{
			FVector Dir = FMath::VRand();
			Dir.Z *= 0.3f;
			Dir.Normalize();
			const FVector Spot = P + Dir * FMath::FRandRange(30000.f, 40000.f);
			const FExoZone& SZ = ExoData::ZoneAt(Spot);
			if (SZ.bSafe) continue;
			bool bCrowded = false;
			for (AExoShip* O : Ships) if (FVector::DistSquared(O->GetActorLocation(), Spot) < FMath::Square(25000.0)) { bCrowded = true; break; }
			if (bCrowded) continue;
			FRandomStream Rng(FMath::Rand());
			const EExoNpc Type = ExoData::PickNpcForTier(Rng, SZ.Tier);
			const int32 Pack = Type == EExoNpc::Swarmer ? 3 : (Type == EExoNpc::Drone && SZ.Tier >= 2 ? 2 : 1);
			for (int32 i = 0; i < Pack; i++) AExoNPC::SpawnNpc(W, Type, Spot + FMath::VRand() * 1500.f * i, SZ.Tier);
			break;
		}
	}
}
