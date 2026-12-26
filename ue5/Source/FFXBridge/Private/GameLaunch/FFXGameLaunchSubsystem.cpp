#include "GameLaunch/FFXGameLaunchSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "FFXBridgeSettings.h"
#include "GameLaunch/FFXCheckoutMods.h"
#include "GameLaunch/FFXInstall.h"
#include "GameLaunch/FFXInstallCheck.h"
#include "GameLaunch/FFXInstallLocator.h"
#include "GameLaunch/SFFXLaunchStatusOverlay.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sync/FFXFrameGateLayout.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

#define LOCTEXT_NAMESPACE "FFXGameLaunch"

namespace
{
    constexpr float  TickIntervalSeconds = 0.25f;
    // Bot: FFX's own start takes about 13 s before its first frame.
    constexpr double StartTimeoutSeconds = 120.0;
}

bool UFFXGameLaunchSubsystem::IsWanted()
{
    if (IsRunningCommandlet() || IsRunningDedicatedServer() || FApp::IsUnattended()) return false;
    if (FParse::Param(FCommandLine::Get(), TEXT("FFXNoAutoLaunch"))) return false;
#if WITH_EDITOR
    if (GIsEditor) return GetDefault<UFFXBridgeSettings>()->bLaunchFFXInEditor;
#endif
    return true;
}

void UFFXGameLaunchSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!IsWanted()) return;

    FrameGate.Open(FFXFrameGateLayout::SectionName, FFXFrameGateLayout::SectionSize, false);
    Launch();
    TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UFFXGameLaunchSubsystem::Tick), TickIntervalSeconds);
#if WITH_EDITOR
    FEditorDelegates::PreBeginPIE.AddUObject(this, &UFFXGameLaunchSubsystem::OnPlayStarting);
#endif
}

void UFFXGameLaunchSubsystem::Deinitialize()
{
#if WITH_EDITOR
    FEditorDelegates::PreBeginPIE.RemoveAll(this);
#endif
    FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
    RemoveOverlay();
    Process.Reset();
    FrameGate.Close();
    Super::Deinitialize();
}

void UFFXGameLaunchSubsystem::Launch()
{
    State          = ELaunchState::Starting;
    StartedSeconds = FPlatformTime::Seconds();
    Process.Reset();

    const FFXInstall Install = FFXInstallLocator::Locate();
    LogsDirectory = Install.LogsDirectory();

    if (FfxExists())
    {
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: FFX already runs; using it"));
        Message = FText::GetEmpty();
        return;
    }

#if WITH_EDITOR
    if (const FString Problem = FFXCheckoutMods::Install(Install); !Problem.IsEmpty())
    {
        Fail(FText::Format(LOCTEXT("CheckoutModsFailed", "This project's mods couldn't be installed in FFX: {0}"), FText::FromString(Problem)));
        return;
    }
    StartedSeconds = FPlatformTime::Seconds();
#endif

    if (TOptional<FText> Problem = FFXInstallCheck::FirstLaunchProblem(Install))
    {
        Fail(*Problem);
        return;
    }

    Process = MakeUnique<FFXGameProcess>();
    const FString Error = Process->Start(Install);
    if (!Error.IsEmpty())
    {
        Fail(FText::Format(LOCTEXT("StartFailed", "FFX couldn't be started: {0}"), FText::FromString(Error)));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: started FFX from %s (stage0 pid %u)"), *Install.Directory(), Process->Pid());
    Message = LOCTEXT("Starting", "Starting FINAL FANTASY X...");
}

// Bot: Ends an FFX it started that never came up, which would otherwise run on unseen.
void UFFXGameLaunchSubsystem::Fail(const FText& Reason)
{
    Process.Reset();
    State      = ELaunchState::Failed;
    Message    = Reason;
    bFfxExists = FfxExists();
    UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s"), *Reason.ToString());
}

bool UFFXGameLaunchSubsystem::Tick(float DeltaTime)
{
    if (State == ELaunchState::Starting) WatchStart();
    else if (State == ELaunchState::Running) WatchRunning();
    else if (State == ELaunchState::Failed) WatchFailed();

    ShowOverlayOnGameViewport();
    return true;
}

// Bot: A play session after FFX closed, or after a failed start, connects to or starts FFX again.
void UFFXGameLaunchSubsystem::OnPlayStarting(bool bIsSimulating)
{
    if (State == ELaunchState::Failed || State == ELaunchState::Closed) Launch();
}

void UFFXGameLaunchSubsystem::WatchStart()
{
    if (Process && !Process->IsRunning())
    {
        Fail(FText::Format(LOCTEXT("Exited", "FFX closed unexpectedly.\nFahrenheit's logs are in {0}."), FFXInstall::Shown(LogsDirectory)));
        return;
    }
    if (FfxIsUp())
    {
        State = ELaunchState::Running;
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: FFX is up after %.1f s"), FPlatformTime::Seconds() - StartedSeconds);
        return;
    }
    if (FPlatformTime::Seconds() - StartedSeconds > StartTimeoutSeconds)
    {
        Fail(FText::Format(LOCTEXT("ModSilent", "FFX is running, but its ffx-ue5-bridge mod didn't answer within {0} seconds.\nClose FFX, then start the game again. Fahrenheit's logs are in {1}."),
                           FText::AsNumber(StartTimeoutSeconds), FFXInstall::Shown(LogsDirectory)));
    }
}

// Bot: A connected FFX that closes closes the game, or in the editor ends its play session.
void UFFXGameLaunchSubsystem::WatchRunning()
{
    if (FfxIsUp() || FfxExists()) return;

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: FFX closed; closing the game"));
#if WITH_EDITOR
    if (GIsEditor)
    {
        if (GEditor && GEditor->PlayWorld) GEditor->RequestEndPlayMap();
        State = ELaunchState::Closed;
        return;
    }
#endif
    FPlatformMisc::RequestExit(false, TEXT("FFX closed"));
}

// Bot: An FFX started after a failure is the player launching from Fahrenheit, whose mod starts a game of its own, so this
// one makes way. The editor connects to it at its next play session instead.
void UFFXGameLaunchSubsystem::WatchFailed()
{
    if (GIsEditor) return;

    const bool bExisted = bFfxExists;
    bFfxExists = FfxExists();
    if (bFfxExists && !bExisted) FPlatformMisc::RequestExit(false, TEXT("FFX was started from Fahrenheit"));
}

bool UFFXGameLaunchSubsystem::FfxExists()
{
    return FPlatformProcess::IsApplicationRunning(TEXT("FFX.exe"));
}

// Bot: The mod beats the frame gate's heartbeat from its first frame on, holding or running.
bool UFFXGameLaunchSubsystem::FfxIsUp() const
{
#if PLATFORM_WINDOWS
    return FrameGate.IsOpen()
        && ::GetTickCount() - FrameGate.ReadUInt32(FFXFrameGateLayout::OffFfxHeartbeat) < FFXFrameGateLayout::HeartbeatStaleMilliseconds;
#else
    return false;
#endif
}

void UFFXGameLaunchSubsystem::ShowOverlayOnGameViewport()
{
    UGameViewportClient* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
    if (OverlayViewport.Get() == Viewport) return;

    RemoveOverlay();
    if (!Viewport) return;

    if (!Overlay)
    {
        TWeakObjectPtr<UFFXGameLaunchSubsystem> Self(this);
        Overlay = SNew(SFFXLaunchStatusOverlay)
            .Message_Lambda([Self]() { return Self.IsValid() ? Self->Message : FText(); })
            .Visibility_Lambda([Self]() { return Self.IsValid() && (Self->State == ELaunchState::Starting || Self->State == ELaunchState::Failed) ? EVisibility::Visible : EVisibility::Collapsed; });
    }
    Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 1000);
    OverlayViewport = Viewport;
}

void UFFXGameLaunchSubsystem::RemoveOverlay()
{
    if (UGameViewportClient* Viewport = OverlayViewport.Get(); Viewport && Overlay) Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    OverlayViewport.Reset();
}

#undef LOCTEXT_NAMESPACE
