#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXInteractionTypes.h"
#include "Templates/PimplPtr.h"
#include "FFXInteractionSubsystem.generated.h"

class FFFXInteractionState;

// Who and what the player can talk to, open and use: people, chests, save spheres, shops and the rest, which of them is in reach
// and which the player is at.
UCLASS(MinimalAPI)
class UFFXInteractionSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // All there is in the room now, near or far, opened chests that can still be looked at included. In battle, the room's.
    UFUNCTION(BlueprintPure, Category = "FFX|Interaction")
    FFXBRIDGE_API const TArray<FFFXInteractable>& GetInteractables() const;

    // Where one is now: people walk about. The middle of an area. False when the room has none of that id.
    UFUNCTION(BlueprintPure, Category = "FFX|Interaction")
    FFXBRIDGE_API bool GetInteractableLocation(int32 Id, FVector& Location) const;

    // The one that pressing the confirm button would start with now. False when that would start nothing, as in battle or while
    // the player is at one already.
    UFUNCTION(BlueprintPure, Category = "FFX|Interaction")
    FFXBRIDGE_API bool GetInReach(FFFXInteractable& Interactable) const;

    // The one the player is talking to, opening or using. False when there is none.
    UFUNCTION(BlueprintPure, Category = "FFX|Interaction")
    FFXBRIDGE_API bool GetCurrent(FFFXInteractable& Interactable) const;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Interaction")
    FFFXInteractionEvent OnEnteredReach;

    // It is no longer the one in reach: the player went away or turned from it, another is nearer, or they started with it.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Interaction")
    FFFXInteractionEvent OnLeftReach;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Interaction")
    FFFXInteractionEvent OnStarted;

    // The player is done with it, or left the room.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Interaction")
    FFFXInteractionEvent OnEnded;

    // The player got what a chest holds, or was given something the same way by someone or by a scene. Not what they buy or win.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Interaction")
    FFFXTreasureEvent OnTreasureReceived;

private:
    void RaiseLeftReach();
    void RaiseEnteredReach();
    void RaiseCurrent();
    void RaiseTreasures(bool bSameGame);

    TPimplPtr<FFFXInteractionState> State;
};
