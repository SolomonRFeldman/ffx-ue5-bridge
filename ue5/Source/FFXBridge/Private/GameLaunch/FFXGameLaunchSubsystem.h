#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "FFXSharedMemoryChannel.h"
#include "GameLaunch/FFXGameProcess.h"
#include "Subsystems/EngineSubsystem.h"
#include "FFXGameLaunchSubsystem.generated.h"

class SFFXLaunchStatusOverlay;
class UGameViewportClient;

// Bot: Connects to the FFX that already runs, as when the mod in it started this game, or starts the player's FFX hidden
// as UE5 starts and ends it with UE5; a screen over the play view shows until FFX is up, or why it couldn't start. Once
// connected, FFX closing closes the game.
UCLASS()
class UFFXGameLaunchSubsystem : public UEngineSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    enum class ELaunchState : uint8 { Starting, Running, Failed, Closed };

    static bool IsWanted();

    void Launch();
    void Fail(const FText& Reason);
    bool Tick(float DeltaTime);
    void WatchStart();
    void WatchRunning();
    void WatchFailed();
    void OnPlayStarting(bool bIsSimulating);
    bool FfxIsUp() const;
    static bool FfxExists();
    void ShowOverlayOnGameViewport();
    void RemoveOverlay();

    ELaunchState State = ELaunchState::Starting;
    FText Message;
    TUniquePtr<FFXGameProcess> Process;
    FString LogsDirectory;
    double StartedSeconds = 0.0;
    bool bFfxExists = false;
    FFXSharedMemoryChannel FrameGate;
    FTSTicker::FDelegateHandle TickHandle;
    TSharedPtr<SFFXLaunchStatusOverlay> Overlay;
    TWeakObjectPtr<UGameViewportClient> OverlayViewport;
};
