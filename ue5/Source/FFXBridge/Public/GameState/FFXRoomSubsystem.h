#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXRoomTypes.h"
#include "Templates/PimplPtr.h"
#include "FFXRoomSubsystem.generated.h"

class FFFXRoomViews;
class UFFXSessionSubsystem;

// The room FFX is in: where the player is in the world, and where they can go from there. A battle leaves the player in it, and
// ends back in it. What the place looks like is the level's.
UCLASS(MinimalAPI)
class UFFXRoomSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // FFX's number for the room, by which exits lead to it.
    UFUNCTION(BlueprintPure, Category = "FFX|Room")
    FFXBRIDGE_API int32 GetId() const;

    // The place as FFX's saves show it, in the game's language, e.g. "Besaid - Waterfall Way"; empty on the title screens.
    UFUNCTION(BlueprintPure, Category = "FFX|Room")
    FFXBRIDGE_API const FString& GetPlaceName() const;

    // FFX's own name for the level the room is played on, e.g. "map/bsil/bsil05". In a battle with a level of its own, the one FFX
    // goes back to.
    UFUNCTION(BlueprintPure, Category = "FFX|Room")
    FFXBRIDGE_API const FString& GetLevelName() const;

    // Which of the room's entrances the player came in by.
    UFUNCTION(BlueprintPure, Category = "FFX|Room")
    FFXBRIDGE_API int32 GetEntrance() const;

    // The room the player came from.
    UFUNCTION(BlueprintPure, Category = "FFX|Room")
    FFXBRIDGE_API int32 GetPreviousRoomId() const;

    // The room's exits, in battle too. When a scene opens with a battle in another room, there are none until it ends.
    UFUNCTION(BlueprintPure, Category = "FFX|Room", meta = (DisplayName = "Get Exits"))
    FFXBRIDGE_API const TArray<FFFXRoomExit>& GetExits() const;

    // The whole room is under water, as the last of the Al Bhed ruins is. False where there is air above the water, also while
    // the player swims.
    UFUNCTION(BlueprintPure, Category = "FFX|Room")
    FFXBRIDGE_API bool IsUnderwater() const;

    // The player is leaving this room for another: fires as FFX sets off, with On Entering. The room stays this one until the
    // next is in.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Room")
    FFFXRoomEvent OnLeaving;

    // FFX sets off for another room, about a second before On Entered.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Room")
    FFFXRoomEvent OnEntering;

    // The player left a room for another. Fires with On Entered, once the next room is in. A battle leaves no room.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Room")
    FFFXRoomEvent OnLeft;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Room")
    FFFXRoomEvent OnEntered;

private:
    // Bot: What the events have told of.
    struct FTold
    {
        int32 Id = INDEX_NONE;
        FString LevelName;
        int32 NextId = INDEX_NONE;
        uint32 GamesStarted = 0;
    };

    void RaiseArrival(const FTold& Before, const FTold& Now);
    void RaiseDeparture(const FTold& Before, const FTold& Now);

    TPimplPtr<FFFXRoomViews> Views;
    UPROPERTY(Transient)
    TObjectPtr<UFFXSessionSubsystem> Session;
    FTold Told;
};
