// EXODUS - the universe: streams procedural sectors around players, owns world state that changes
// (mined asteroids, looted ruins, planet deposits, discoveries), lighting, starfield and the Ark station.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExoTypes.h"
#include "ExoWorldGen.h"
#include "ExoUniverse.generated.h"

class AExoSector;
class AExoShip;
class UDirectionalLightComponent;
class UPostProcessComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

UENUM()
enum class EExoFx : uint8 { Explosion, Hit, Warp, LevelUp, RockBurst };

UCLASS(Config = Game)
class EXODUS_API AExoUniverse : public AActor
{
	GENERATED_BODY()

public:
	AExoUniverse();

	static AExoUniverse* Get(const UObject* WorldContext);

	// ---- replicated world state
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus")
	int32 Seed = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Depleted)
	TArray<FExoThingId> DepletedAsteroids;

	UPROPERTY(ReplicatedUsing = OnRep_Sites)
	TArray<FExoThingId> ActiveSites;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Exodus")
	TArray<FExoDiscovery> Discoveries;

	// ---- config (Config/DefaultGame.ini, section [/Script/Exodus.ExoUniverse])
	UPROPERTY(Config, EditAnywhere, Category = "Exodus|Visuals") float SunIntensity = 8.f;
	UPROPERTY(Config, EditAnywhere, Category = "Exodus|Visuals") float FillIntensity = 1.5f;
	UPROPERTY(Config, EditAnywhere, Category = "Exodus|Visuals") float ExposureBias = 0.f;
	UPROPERTY(Config, EditAnywhere, Category = "Exodus|Visuals") float GlowStrength = 12.f;
	UPROPERTY(Config, EditAnywhere, Category = "Exodus|Visuals") int32 StarfieldCount = 1500;

	// ---- queries (all machines)
	TSharedPtr<FExoSectorData> GetSector(FIntPoint Key);
	void ForEachBodyNear(const FVector& P, TFunctionRef<void(const FExoBodyData&)> Fn);
	void ForEachSiteNear(const FVector& P, TFunctionRef<void(const FExoSiteData&, int32 Index, FIntPoint Key)> Fn);
	AExoSector* FindLoadedSector(FIntPoint Key) const;
	bool IsSiteActive(FIntPoint Key, int32 Index) const;

	// ---- server-side gameplay
	void DamageAsteroid(FIntPoint Key, int32 Index, float Damage, AExoShip* Shooter);
	/** Takes up to Want units from a planet/star/black hole's regenerating deposits. Returns units taken. */
	int32 TakeBodyStock(const FExoBodyData& Body, int32 Want);
	int32 GetBodyStock(const FExoBodyData& Body);
	/** Returns true if this was the first discovery of this world. */
	bool RegisterDiscovery(const FExoBodyData& Body, const FString& By);

	/** Cosmetic effect on every client near the location (unreliable). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFx(FVector_NetQuantize Location, float Size, FLinearColor Color, EExoFx Kind);
	static void SpawnLocalFx(UWorld* World, const FVector& Location, float Size, const FLinearColor& Color, EExoFx Kind);

	double ServerTime() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UFUNCTION() void OnRep_Depleted();
	UFUNCTION() void OnRep_Sites();

private:
	void StreamSectors();
	void ServerUpdateSites();
	void ServerRespawnAsteroids();
	void ApplyDepletionToLoadedSectors();
	void BuildStation();
	void BuildStarfield();
	void UpdateLocalAmbience(float DeltaSeconds);
	bool GetLocalViewPoint(FVector& OutLoc) const;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Fill;
	UPROPERTY() TObjectPtr<UPostProcessComponent> PostProcess;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Starfield;
	UPROPERTY() TObjectPtr<USceneComponent> StationRing;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> StationLights;

	UPROPERTY() TMap<FIntPoint, TObjectPtr<AExoSector>> LoadedSectors;
	TMap<FIntPoint, TSharedPtr<FExoSectorData>> SectorCache;

	// server-only state
	TMap<FExoThingId, float> AsteroidHp;
	TMap<FExoThingId, double> AsteroidRespawnAt;
	TMap<FExoThingId, double> SiteResetAt;
	TMap<FString, FVector2D> BodyStock; // X = stock, Y = last update time

	float StreamTimer = 0.f;
	float SiteTimer = 0.f;
	float AmbienceTime = 0.f;
};
