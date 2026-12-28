#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXStoryTypes.h"
#include "Templates/PimplPtr.h"
#include "FFXStorySubsystem.generated.h"

class FFFXStoryViews;
class FFFXVariableListeners;
class UFFXSessionSubsystem;
class UFFXTableReader;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXStoryProgressed, int32, Progress, int32, PreviousProgress);

// How far the player is in the story and its side quests, and every variable FFX's scripts keep in the save.
UCLASS(MinimalAPI)
class UFFXStorySubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    FFXBRIDGE_API virtual void Deinitialize() override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // FFX's own number for how far the story is. It goes up through the game, in steps of any size.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API int32 GetProgress() const;

    // Whether the player found an Al Bhed primer, by its volume: 1 to 26.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API bool HasPrimer(int32 Volume) const;

    // Whether the player found the sphere that lies in a place.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API bool HasJechtSphere(EFFXJechtSphere Sphere) const;

    // How far the player is with the celestial weapon of a party member, by character id: 0 to 6.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API EFFXCelestialWeapon GetCelestialWeapon(int32 CharacterId) const;

    // Whether the player won an aeon the story doesn't give them.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API bool HasOptionalAeon(EFFXOptionalAeon Aeon) const;

    // Whether the airship's list offers a place now.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API bool IsAirshipPlaceUnlocked(EFFXAirshipPlace Place) const;

    // How fond a character is of Tidus, by character id: 0 to 7. FFX picks who a few scenes are with by it.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API int32 GetAffection(int32 CharacterId) const;

    // Every kind of monster caught for the monster arena. The three sizes of Piranha are one kind, as are those of Splasher.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API TArray<FFFXCapture> GetCaptures() const;

    // How many of a monster's kind were caught for the monster arena, by monster id: up to 10, and 0 for one that can't
    // be caught.
    UFUNCTION(BlueprintPure, Category = "FFX|Story")
    FFXBRIDGE_API int32 GetCaptureCount(int32 MonsterId) const;

    // Any variable of FFX's scripts, or anything else in the save, by its offset from the save's start, e.g. 0xBEC, UInt16 for
    // the story's progress. Fahrenheit's SaveData and the FFX Data Parser give offsets this way; those inside a script are
    // 0x1EC less.
    UFUNCTION(BlueprintPure, Category = "FFX|Story", meta = (DisplayName = "Get FFX Variable"))
    FFXBRIDGE_API int32 GetVariable(int32 Offset, EFFXVariableType Type) const;

    // The same for the few FFX stores as a float.
    UFUNCTION(BlueprintPure, Category = "FFX|Story", meta = (DisplayName = "Get FFX Float Variable"))
    FFXBRIDGE_API float GetFloatVariable(int32 Offset) const;

    // Calls Handler each time a variable changes, for as long as Owner lives or until StopListening. Loading a game or beginning one
    // doesn't count: OnGameLoaded and OnNewGameStarted tell of that. In Blueprint, it's the node Listen For FFX Variable.
    FFXBRIDGE_API FDelegateHandle OnVariableChanged(int32 Offset, EFFXVariableType Type, const UObject* Owner, TFunction<void(int32 Value, int32 PreviousValue)> Handler);
    FFXBRIDGE_API void StopListening(FDelegateHandle Listener);

    // The story moved on. Not for a game that is loaded or begun.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Story")
    FFFXStoryProgressed OnProgressed;

private:
    // Bot: Whether what changed since the last update happened in the game being played, not by changing game.
    bool IsSameGame();

    TPimplPtr<FFFXStoryViews> Views;
    TPimplPtr<FFFXVariableListeners> Listeners;
    UPROPERTY(Transient)
    TObjectPtr<UFFXSessionSubsystem> Session;
    UPROPERTY(Transient)
    TObjectPtr<UFFXTableReader> Tables;
    int32 ToldProgress = 0;
    uint32 ToldGamesStarted = 0;
};
