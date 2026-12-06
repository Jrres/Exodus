// EXODUS - server rules: spawns the universe, places pilots at the Ark, loads/saves profiles,
// and runs the enemy director that keeps the deep regions dangerous.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ExoGameMode.generated.h"

class UExoSaveGame;
class AExoShip;

UCLASS(Config = Game)
class EXODUS_API AExoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AExoGameMode();

	/** Fixed universe seed. 0 = random on first launch, then remembered in the save. */
	UPROPERTY(Config, EditAnywhere, Category = "Exodus") int32 UniverseSeed = 0;
	/** Seconds between autosaves. */
	UPROPERTY(Config, EditAnywhere, Category = "Exodus") float AutosaveInterval = 30.f;
	/** Multiplier on how many enemies the director keeps around each pilot. */
	UPROPERTY(Config, EditAnywhere, Category = "Exodus") float EnemyDensity = 1.f;

	static void Broadcast(const UObject* WorldContext, const FString& Text, const FLinearColor& Color);
	static void SaveNow(const UObject* WorldContext);

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void SaveAll();
	void StoreProfile(AExoShip* Ship);
	void Director();
	FString PilotKey(AController* C) const;

	UPROPERTY() TObjectPtr<UExoSaveGame> Save;
	FTimerHandle SaveTimer;
	FTimerHandle DirectorTimer;
};
