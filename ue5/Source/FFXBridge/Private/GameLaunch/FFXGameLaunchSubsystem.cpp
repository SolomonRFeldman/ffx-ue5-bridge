#include "GameLaunch/FFXGameLaunchSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "FFXBridgeSettings.h"
#include "GameLaunch/FFXFahrenheitLoadOrder.h"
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

    if (FPlatformProcess::IsApplicationRunning(TEXT("FFX.exe")))
    {
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: FFX already runs; using it"));
        Message = LOCTEXT("Attaching", "Connecting to the FFX that's already running...");
        return;
    }

    TOptional<FString> Directory = FFXInstallLocator::Locate();
    if (!Directory)
    {
        Fail(FFXInstallCheck::NotFound());
        return;
    }

    const FFXInstall Install(*Directory);
    LogsDirectory = Install.LogsDirectory();
    if (TOptional<FText> Problem = FFXInstallCheck::FirstProblem(Install))
    {
        Fail(*Problem);
        return;
    }
    if (!FFXFahrenheitLoadOrder::EnsureModListed(Install))
    {
        Fail(FText::Format(LOCTEXT("LoadOrderLocked", "{0} couldn't be added to Fahrenheit's load order.\nAdd a line reading {0} to {1}."),
                           FText::FromString(FFXInstall::ModName), FFXInstall::Shown(Install.LoadOrder())));
        return;
    }

    Process = MakeUnique<FFXGameProcess>();
    const FString Error = Process->Start(Install);
    if (!Error.IsEmpty())
    {
        Process.Reset();
        Fail(FText::Format(LOCTEXT("StartFailed", "FFX couldn't be started: {0}"), FText::FromString(Error)));
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: started FFX from %s (stage0 pid %u)"), **Directory, Process->Pid());
    Message = LOCTEXT("Starting", "Starting FINAL FANTASY X...");
}

void UFFXGameLaunchSubsystem::Fail(const FText& Reason)
{
    State   = ELaunchState::Failed;
    Message = Reason;
    UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s"), *Reason.ToString());
}

bool UFFXGameLaunchSubsystem::Tick(float DeltaTime)
{
    if (State == ELaunchState::Starting) WatchStart();
    else if (State == ELaunchState::Running) WatchRunning();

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
        Fail(Process
            ? FText::Format(LOCTEXT("ModSilent", "FFX started, but the ffx-ue5 mod didn't answer within {0} seconds.\nFahrenheit's logs are in {1}."),
                            FText::AsNumber(StartTimeoutSeconds), FFXInstall::Shown(LogsDirectory))
            : LOCTEXT("ForeignFfx", "An FFX is already running without the ffx-ue5 mod.\nClose it, then start the game again."));
    }
}

// Bot: A connected FFX that closes closes the game, or in the editor ends its play session.
void UFFXGameLaunchSubsystem::WatchRunning()
{
    if (FfxIsUp() || FPlatformProcess::IsApplicationRunning(TEXT("FFX.exe"))) return;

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
