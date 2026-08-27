#include "FFXBridgeComponent.h"

#include "FFXBridgeCameraComponent.h"
#include "UiCapture/FFXBridgeHud.h"
#include "Effects/FFXEffectStreamSubsystem.h"
#include "PostProcess/FFXCrossFade.h"
#include "PostProcess/FFXFrozenFrame.h"
#include "PostProcess/FFXScreenCover.h"
#include "PostProcess/FFXFilterCover.h"
#include "PostProcess/FFXFilterRamp.h"
#include "SceneCapture/FFXCameraPose.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

UFFXBridgeComponent::UFFXBridgeComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UFFXBridgeComponent::BeginPlay()
{
    Super::BeginPlay();

    InputForwarder.Open();
    FilterState.Open();

    EnsureCamera();
    ActivateCamera();
    SpawnHUD();
}

void UFFXBridgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (bDriveCamera)
    {
        EnsureCamera();
        if (TargetCamera)
        {
            DriveCamera();
        }
    }

    if (bForwardInput && InputForwarder.IsConnected())
    {
        InputForwarder.Update(GetPlayerController());
    }

    DriveFrameAccurateFilters(DeltaTime);
}

void UFFXBridgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    InputForwarder.Close();
    FilterState.Close();
    Super::EndPlay(EndPlayReason);
}

void UFFXBridgeComponent::EnsureCamera()
{
    if (TargetCamera)
        return;

    AActor* Owner = GetOwner();
    if (!Owner)
        return;

    UCameraComponent* Existing = Owner->FindComponentByClass<UCameraComponent>();
    if (Existing)
    {
        TargetCamera = Existing;
        return;
    }

    if (bAutoCreateCamera)
    {
        TargetCamera = NewObject<UFFXBridgeCameraComponent>(Owner, TEXT("FFXBridgeCamera"));
        TargetCamera->SetupAttachment(Owner->GetRootComponent());
        TargetCamera->RegisterComponent();
        TargetCamera->SetActive(true);
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: Auto-created camera component"));
    }
}

APlayerController* UFFXBridgeComponent::GetPlayerController() const
{
    return UGameplayStatics::GetPlayerController(this, 0);
}

void UFFXBridgeComponent::ActivateCamera()
{
    if (!TargetCamera)
        return;

    AActor* Owner = GetOwner();
    if (!Owner)
        return;

    APlayerController* PC = GetPlayerController();
    if (PC)
    {
        PC->SetViewTarget(Owner);
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: Set bridge camera as view target"));
    }
}

void UFFXBridgeComponent::DriveCamera()
{
    float Block[FFXCameraLatchChannel::BlockFloats];
    if (CameraLatch.TryReadNewer(Block))
    {
        FFXStreamCamera Published;
        Published.Read(Block);
        if (Published.HasInverseViewProjection())
        {
            constexpr int32 MaxHistory = 8;
            LatchHistory.Add({ CameraLatch.GetLastFrameId(), Published });
            if (LatchHistory.Num() > MaxHistory)
            {
                LatchHistory.RemoveAt(0, LatchHistory.Num() - MaxHistory, EAllowShrinking::No);
            }
        }
    }

    const uint64 Completed = MirrorFence.CompletedValue();
    for (int32 i = LatchHistory.Num() - 1; i >= 0; --i)
    {
        const FLatchSample& Candidate = LatchHistory[i];
        if (Candidate.FrameId > Completed) continue;

        if (Candidate.FrameId != SelectedLatchFrameId)
        {
            SelectedLatchFrameId = Candidate.FrameId;
            SelectedLatchCamera  = Candidate.Camera;
            ApplyCameraSample(FFXCameraPose::From(SelectedLatchCamera));
        }
        break;
    }
}

void UFFXBridgeComponent::ApplyCameraSample(const FFXCameraPose& Sample)
{
    TargetCamera->SetWorldLocation(Sample.Position);
    TargetCamera->SetWorldRotation(Sample.Rotation);
    if (Sample.FieldOfView > 0.0f)
    {
        TargetCamera->SetFieldOfView(Sample.FieldOfView);
    }

    if (UFFXBridgeCameraComponent* Bridge = Cast<UFFXBridgeCameraComponent>(TargetCamera))
    {
        Bridge->SetProjectionOffset(Sample.ProjectionOffset);
    }
    else if (!Sample.ProjectionOffset.IsZero() && !bWarnedProjectionOffsetUnsupported)
    {
        bWarnedProjectionOffsetUnsupported = true;
        UE_LOG(LogTemp, Warning,
            TEXT("FFXBridge: the level's camera is a plain UCameraComponent, so FFX's off-centre ")
            TEXT("projection (%f, %f) cannot be applied; the scene will skew against the backdrop ")
            TEXT("as the camera pans. Use UFFXBridgeCameraComponent."),
            Sample.ProjectionOffset.X, Sample.ProjectionOffset.Y);
    }
}

void UFFXBridgeComponent::SpawnHUD()
{
    APlayerController* PC = GetPlayerController();
    if (PC)
    {
        AFFXBridgeHud* Hud = PC->GetHUD<AFFXBridgeHud>();
        if (!Hud)
        {
            Hud = PC->GetWorld()->SpawnActor<AFFXBridgeHud>();
            if (Hud)
            {
                PC->MyHUD = Hud;
                UE_LOG(LogTemp, Log, TEXT("FFXBridge: HUD spawned"));
            }
        }
    }
}

namespace
{
    float CrossFadeOpacity(const FFXScreenFilterSlotState& Slot, float SecondsSinceFrame)
    {
        const float Value = Slot.Duration / 128.0f;
        const float Limit = Slot.Target / 128.0f;
        const float Rate  = (Limit >= Value ? 30.0f : -30.0f) * Slot.Step / 128.0f;

        return FMath::Clamp(FFXFilterRamp{ Value, Rate, Limit }.At(SecondsSinceFrame), 0.0f, 1.0f);
    }
}

void UFFXBridgeComponent::DriveFrameAccurateFilters(float DeltaTime)
{
    UWorld* World = GetWorld();
    UFFXEffectStreamSubsystem* Effects = World ? World->GetSubsystem<UFFXEffectStreamSubsystem>() : nullptr;
    FFXCrossFade* CrossFade = Effects ? Effects->GetCrossFade() : nullptr;
    FFXFrozenFrame* FrozenFrame = Effects ? Effects->GetFrozenFrame() : nullptr;
    FFXScreenCover* ScreenCover = Effects ? Effects->GetScreenCover() : nullptr;

    APlayerController* PC = GetPlayerController();
    AFFXBridgeHud* Hud = PC ? PC->GetHUD<AFFXBridgeHud>() : nullptr;

    const uint32 FrameId = GetLatchFrameId();

    SecondsSinceFrame = FrameId == LastFilterFrameId ? SecondsSinceFrame + DeltaTime : 0.0f;
    LastFilterFrameId = FrameId;

    FFXScreenFilterFrame Frame;
    if (!FilterState.TryGet(FrameId, Frame))
    {
        if (CrossFade) CrossFade->SetOpacity(0.0f);
        if (FrozenFrame) FrozenFrame->SetHeld(false);
        if (ScreenCover) ScreenCover->SetColour(FLinearColor::Transparent);
        return;
    }

    // Bot: Both of FFX's freeze-and-draw filters work off the one snapshot, so either one holds it.
    if (FrozenFrame)
    {
        FrozenFrame->SetHeld(
            Frame.Drew(EFFXFilterDraw::BlendFrame) || Frame.Drew(EFFXFilterDraw::BrokenScreen));
    }

    if (CrossFade)
    {
        const FFXScreenFilterSlotState* Slot = Frame.FindActive(EFFXScreenFilterMode::CrossFade);
        CrossFade->SetOpacity(Slot ? CrossFadeOpacity(*Slot, SecondsSinceFrame) : 0.0f);
    }

    if (ScreenCover)
    {
        ScreenCover->SetColour(
            Frame.Drew(EFFXFilterDraw::ScreenCover) ? Frame.CoverColour : FLinearColor::Transparent);
    }

    if (Hud)
    {
        for (int32 Slot = 0; Slot < FFXScreenFilterFrame::SlotCount; ++Slot)
        {
            Hud->SetCover(Slot, FFXFilterCover::Of(Frame.Slots[Slot], SecondsSinceFrame));
        }
    }
}
