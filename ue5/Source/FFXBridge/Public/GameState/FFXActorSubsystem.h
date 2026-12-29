#pragma once

#include "ActorReplacement/FFXActorTypes.h"
#include "CoreMinimal.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "StandIns/FFXStandInClaims.h"
#include "Templates/PimplPtr.h"
#include "FFXActorSubsystem.generated.h"

class FFFXActorRoster;
class FFFXActorStandIns;
class UFFXSessionSubsystem;

// Bot: What an actor's events have told of it. MotionVersion is its last motion's.
USTRUCT()
struct FFFXToldActor
{
    GENERATED_BODY()

    uint32 MotionVersion = 0;
    bool bSwimming = false;
    bool bBabbling = false;
};

// FFX's actors: its characters, monsters and weapons, and the things in a room that move or are held. Rooms and battles share them.
// Each one says itself where it is, what it does and which Blueprints stand in for it.
UCLASS(MinimalAPI)
class UFFXActorSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // Every actor FFX has now, also those it doesn't draw.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor", meta = (DisplayName = "Get FFX Actors"))
    FFXBRIDGE_API TArray<UFFXActor*> GetActors() const;

    // Those of one model, by its path, e.g. "chr/pc/c001" for Tidus.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor", meta = (DisplayName = "Get FFX Actors With Model"))
    FFXBRIDGE_API TArray<UFFXActor*> GetActorsWithModel(const FString& Model) const;

    // The FFX actor a stand-in is there for, also from its own BeginPlay and EndPlay. None for an actor that is no stand-in,
    // or for one that is gone but stays until its own effects end.
    UFUNCTION(BlueprintPure, Category = "FFX|Actor", meta = (DisplayName = "Get FFX Actor Of Stand-In", DefaultToSelf = "StandIn"))
    FFXBRIDGE_API UFFXActor* GetActorOf(const AActor* StandIn) const;

    // FFX has a new actor. Its stand-ins aren't there yet. It doesn't fire while a save loads or a new game
    // starts: once that is done, ask Get FFX Actors.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Actor")
    FFFXActorEvent OnAppeared;

    // FFX took an actor away. It still says what it last was, such as its model and place. It doesn't fire for those that go as a
    // save loads or a new game starts.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Actor")
    FFFXActorEvent OnLeft;

    // Bot: The bridge's, for what plays and places FFX's models. Slot is one of FFX's actor array; null for one not in use.
    UFFXActor* GetActorInSlot(int32 Slot) const;
    TArray<AActor*> GetAllStandIns() const;
    // Bot: Counts FFX's updates, 30 a second.
    uint32 GetTick() const;

    // Bot: The spawner's: a stand-in is about to begin play, or is gone.
    void AddStandIn(AActor& StandIn, UFFXActor& Actor, EFFXStandInRole Role);
    void RemoveStandIn(const AActor& StandIn);

    // Bot: An actor's own, for what it answers.
    bool IsModelReplaced(uint16 ModelId) const;
    TArray<AActor*> FindStandIns(const UFFXActor& Actor, TOptional<EFFXStandInRole> Role) const;
    uint32 GetFrameId() const;

private:
    void RaiseAnimation(UFFXActor& Actor, uint32& ToldMotionVersion, bool bSilent);

    TPimplPtr<FFFXActorRoster> Roster;
    TPimplPtr<FFFXActorStandIns> StandIns;
    // Bot: Of the replacements at this revision, worked out when asked.
    mutable TSet<uint16> ReplacedModels;
    mutable uint32 ReplacementsRevision = 0;
    UPROPERTY(Transient)
    TObjectPtr<UFFXSessionSubsystem> Session;

    UPROPERTY(Transient)
    TMap<TObjectPtr<UFFXActor>, FFFXToldActor> ToldActors;
    uint32 ToldGamesStarted = 0;
};
