#pragma once

#include "CoreMinimal.h"
#include "FFXBridgeLink.h"
#include "StandIns/FFXStandInClaims.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/SoftObjectPtr.h"
#include "FFXActorStandInSpawner.generated.h"

class UFFXActor;
class UFFXActorSubsystem;
class UFFXLevelSubsystem;
struct FFFXActorStandIn;

// Bot: Spawns on each FFX actor the stand-ins claiming its model, replacements and additions, or else, in a room whose actors are
// realized, FFX's own model lit by UE5 (AFFXRealizedActor), and tells UFFXActorSubsystem. They retire (FFXStandInRetirement) once
// the actor is gone or other stand-ins claim its model. One that destroys itself isn't respawned.
UCLASS()
class UFFXActorStandInSpawner : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldEndPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);

    // Bot: Each new FFX update, before any actor ticks: every FFX actor in it has its stand-ins.
    FSimpleMulticastDelegate OnStandInsReady;

private:
    struct FModelStandIn
    {
        TSoftClassPtr<AActor> Class;
        EFFXStandInRole Role = EFFXStandInRole::Replaces;

        bool operator==(const FModelStandIn& Other) const { return Class == Other.Class && Role == Other.Role; }
    };

    // Bot: What was spawned on one FFX actor, and from what.
    struct FSpawned
    {
        TArray<FModelStandIn> StandIns;
        TArray<TWeakObjectPtr<AActor>> Actors;
    };

    void OnWorldPreActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    // Bot: Whether the stand-ins of any model may differ from the last update's.
    bool FollowStandIns();
    void IndexStandIns(const TArray<FFFXActorStandIn>& StandIns, EFFXStandInRole Role);
    TArray<FModelStandIn> StandInsOf(uint16 ModelId) const;
    void RetireOutdated(bool bStandInsChanged);
    void SpawnMissing();
    FSpawned SpawnOn(UFFXActor& FfxActor);
    void Retire(const FSpawned& Spawned);
    // Bot: Hands on the realized models that show, whose FFX actors can stop drawing.
    void PublishShownRealizedModels() const;

    UPROPERTY(Transient)
    TObjectPtr<UFFXActorSubsystem> Actors;
    UPROPERTY(Transient)
    TObjectPtr<UFFXLevelSubsystem> FfxLevel;
    FFXBridgeLink Bridge;
    FDelegateHandle PreActorTickHandle;

    uint32 IndexedRevision = 0;
    FString Level;
    TMap<uint16, TArray<FModelStandIn>> StandInsByModel;

    // Bot: Every FFX actor seen, also with nothing spawned on it.
    TMap<TObjectPtr<UFFXActor>, FSpawned> SpawnedOn;
};
