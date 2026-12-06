// EXODUS - server-side persistence: the universe seed, discoveries and every pilot's profile
// (ship components, level, vault). Cargo is saved too, but is lost on death as usual.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ExoTypes.h"
#include "ExoSaveGame.generated.h"

UCLASS()
class EXODUS_API UExoSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* SlotName() { return TEXT("ExodusUniverse"); }

	UPROPERTY(SaveGame) int32 Seed = 0;
	UPROPERTY(SaveGame) TArray<FExoDiscovery> Discoveries;
	UPROPERTY(SaveGame) TMap<FString, FExoProfile> Profiles;
};
