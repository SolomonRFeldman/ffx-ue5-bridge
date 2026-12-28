#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXRoomTypes.h"
#include "Misc/Timespan.h"
#include "Templates/PimplPtr.h"
#include "FFXSessionSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFFXSessionEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXSaveSlotEvent, int32, SaveSlot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXPausedChanged, bool, bPaused);

UENUM()
enum class EFFXGameStart : uint8
{
    None,
    Load,
    NewGame,
};

// Bot: The channel ffx.session, from the mod's SessionRecord.cs. Starting is the game that is loading or beginning; LoadCount or
// NewGameCount goes up once its room is in. bPaused is FFX's own pause, not the one asked for here.
USTRUCT()
struct FFFXSessionRecord
{
    GENERATED_BODY()

    UPROPERTY() bool bInPlay = false;
    UPROPERTY() bool bPaused = false;
    UPROPERTY() EFFXGameStart Starting = EFFXGameStart::None;
    UPROPERTY() uint32 LoadCount = 0;
    UPROPERTY() uint32 NewGameCount = 0;
    UPROPERTY() uint32 SaveCount = 0;
    UPROPERTY() int32 LastSavedSlot = INDEX_NONE;
    UPROPERTY() int32 SaveSlot = INDEX_NONE;
    UPROPERTY() int32 PlayTimeSeconds = 0;
};

// Bot: The channel ffx.pause, which the mod's NativePauseModule.cs follows. EndCount goes up each time FFX is to end its own pause.
USTRUCT()
struct FFFXPauseRequest
{
    GENERATED_BODY()

    UPROPERTY() bool bPaused = false;
    UPROPERTY() uint32 EndCount = 0;
};

// The FFX being played: whether it is paused or has a game in play, and which save that is.
UCLASS(MinimalAPI)
class UFFXSessionSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // False in the intro, the title and its New Game / Load Game menu.
    UFUNCTION(BlueprintPure, Category = "FFX|Session")
    FFXBRIDGE_API bool IsInPlay() const;

    // The slot of the save the player last loaded or saved to: 0 for the auto save, -1 for a new game not saved yet.
    UFUNCTION(BlueprintPure, Category = "FFX|Session")
    FFXBRIDGE_API int32 GetSaveSlot() const;

    // How long this game has been played, as FFX's saves show it.
    UFUNCTION(BlueprintPure, Category = "FFX|Session")
    FFXBRIDGE_API FTimespan GetPlayTime() const;

    // The number of the FFX update being shown. It goes up 30 a second, and jumps ahead after SetPaused's pause.
    UFUNCTION(BlueprintPure, Category = "FFX|Session")
    FFXBRIDGE_API int64 GetUpdateNumber() const;

    // Whether the game is paused, by SetPaused or by FFX's own Pause key. UE5 and FFX pause together.
    UFUNCTION(BlueprintPure, Category = "FFX|Session")
    FFXBRIDGE_API bool IsPaused() const;

    // Pauses UE5 and FFX together, or resumes them, whoever paused.
    UFUNCTION(BlueprintCallable, Category = "FFX|Session")
    FFXBRIDGE_API void SetPaused(bool bShouldPause);

    // The player loaded a save, and FFX sets off for the room it opens in. No room event tells of it.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Session")
    FFFXRoomEvent OnGameLoading;

    // A save was loaded and its room is in. It comes alone: no other FFX event tells of what the save changed.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Session")
    FFFXSaveSlotEvent OnGameLoaded;

    // The player began a new game, and FFX sets off for its first room.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Session")
    FFFXRoomEvent OnNewGameStarting;

    // A new game began and its first room is in. It comes alone, as a loaded game does.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Session")
    FFFXSessionEvent OnNewGameStarted;

    // FFX wrote a save, its auto save (slot 0) included.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Session")
    FFFXSaveSlotEvent OnGameSaved;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Session")
    FFFXPausedChanged OnPausedChanged;

    // Bot: The bridge's: SetPaused paused or resumed, for the menu, which stays closed over FFX's own pause.
    TMulticastDelegate<void(bool bPaused)> OnPauseRequested;

    // Bot: The bridge's: only FFX's own Pause key ends this pause, so FFX still needs the player's input.
    bool IsPausedByFfxAlone() const { return bPaused && !bPauseRequested; }

    // Bot: The bridge's: the number of FFX's update being shown.
    void ShowUpdate(uint32 Number);

    // Bot: Whether a game is loading or beginning, and how many have, for the other subsystems to say nothing of what it changes.
    bool IsGameStarting() const;
    uint32 GetGamesStarted() const;

private:
    void FollowFfxPause();
    void RaiseStarting(EFFXGameStart Start);
    bool PauseWorld(bool bShouldPause);
    void TellPaused(bool bNowPaused);

    TPimplPtr<TFFXStateView<FFFXSessionRecord, FFFXSessionRecord>> Record;
    TFFXStateReceiver<FFFXNextRoomRecord> NextRoom;
    TFFXStateSender<FFFXPauseRequest> PauseRequest;
    FFFXSessionRecord Told;
    uint32 UpdateNumber = 0;
    bool bPaused = false;
    bool bPauseRequested = false;
    bool bFfxPaused = false;
    uint32 FfxPausesEnded = 0;
};
