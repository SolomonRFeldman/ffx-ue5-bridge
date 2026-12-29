#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXPlayerSubsystem.generated.h"

class UFFXActor;
class UFFXActorSubsystem;
class UFFXSessionSubsystem;
struct FFFXPlayerRecord;
template <typename TRecord, typename TValue> class TFFXStateView;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFFXPlayerEvent);

// The actor the player walks around as, and whether they may. The rest about them, such as where they are, is asked of that actor.
UCLASS(MinimalAPI)
class UFFXPlayerSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // Whether a script holds the player, for a scene, a talk or a chest alike. Never in battle.
    UFUNCTION(BlueprintPure, Category = "FFX|Player")
    FFXBRIDGE_API bool IsHeldByScript() const;

    // The actor the player walks around as. None on the title screen, in battle and while a script holds the player.
    UFUNCTION(BlueprintPure, Category = "FFX|Player", meta = (DisplayName = "Get Player's FFX Actor"))
    FFXBRIDGE_API UFFXActor* GetActor() const;

    // A script let go of the player. Not as a battle begins in the middle of a scene, a save loads or a new game starts.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Player")
    FFFXPlayerEvent OnReleasedByScript;

    // A script took hold of the player. Not as a scene goes on after a battle, a save loads or a new game starts.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Player")
    FFFXPlayerEvent OnHeldByScript;

private:
    // Bot: What the events have told of.
    struct FTold
    {
        bool bHeldByScript = false;
        uint32 GamesStarted = 0;
    };

    TPimplPtr<TFFXStateView<FFFXPlayerRecord, FFFXPlayerRecord>> Record;
    UPROPERTY(Transient)
    TObjectPtr<UFFXActorSubsystem> Actors;
    UPROPERTY(Transient)
    TObjectPtr<UFFXSessionSubsystem> Session;
    FTold Told;
};
