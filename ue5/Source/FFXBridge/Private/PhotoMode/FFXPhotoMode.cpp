#include "PhotoMode/FFXPhotoMode.h"

#include "Blueprint/WidgetTree.h"
#include "Effects/FFXEffectStreamSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Input/CommonUIInputTypes.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Menu/FFXMenuSounds.h"
#include "PhotoMode/FFXFreeCamera.h"
#include "PhotoMode/FFXPhotoModeInputSettings.h"
#include "PhotoMode/FFXScreenshot.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UFFXPhotoMode::UFFXPhotoMode(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    // Bot: So the menu under it gets no keys, and Circle and Start don't resume the game.
    bIsModal = true;
    // Bot: Not focusable, so CommonUI hands focus to the game viewport, whose keys and mouse fly the camera.
    SetIsFocusable(false);

    static ConstructorHelpers::FObjectFinder<USoundBase> CameraShutter(TEXT("/Engine/VREditor/Sounds/UI/Camera_Shutter.Camera_Shutter"));
    ShutterSound = CameraShutter.Object;
}

void UFFXPhotoMode::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    SetVisibility(ESlateVisibility::HitTestInvisible);

    const UFFXPhotoModeInputSettings& Input = *GetDefault<UFFXPhotoModeInputSettings>();
    FrameworkKeys = Input.MappingContext.LoadSynchronous();
    if (!InputMapping) InputMapping = FrameworkKeys;
    if (!FrameworkKeys) UE_LOG(LogTemp, Error, TEXT("FFXBridge: the photo mode's keys are missing: set a mapping context under Project Settings > FFX Photo Mode Input."));
    Bind(Input.Load(Input.ResetAction), &UFFXPhotoMode::ResetCamera);
    Bind(Input.Load(Input.ScreenshotAction), &UFFXPhotoMode::TakeScreenshot);
    Bind(Input.Load(Input.HidePromptsAction), &UFFXPhotoMode::ToggleOverlay);
    Bind(Input.Load(Input.LeaveAction), &UFFXPhotoMode::Leave);
}

void UFFXPhotoMode::Bind(const UInputAction* Action, void (UFFXPhotoMode::*Handler)())
{
    if (!Action) return;
    FBindUIActionArgs Binding(Action, false, FSimpleDelegate::CreateUObject(this, Handler));
    Binding.InputMode = ECommonInputMode::Game;
    RegisterUIActionBinding(Binding);
}

void UFFXPhotoMode::NativeOnActivated()
{
    FActorSpawnParameters Transient;
    Transient.ObjectFlags |= RF_Transient;
    Camera = GetWorld()->SpawnActor<AFFXFreeCamera>(Transient);
    Camera->TakeOver(*GetOwningPlayer());
    SetFfxInterfaceShown(false);
    bOverlayShown = true;
    ShowOverlay(true);

    // Bot: Last, so a Blueprint's On Activated finds the camera flying.
    Super::NativeOnActivated();
}

void UFFXPhotoMode::NativeOnDeactivated()
{
    if (Camera) Camera->GiveBack();
    Camera = nullptr;
    SetFfxInterfaceShown(true);
    Super::NativeOnDeactivated();
}

TOptional<FUIInputConfig> UFFXPhotoMode::GetDesiredInputConfig() const
{
    return FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently);
}

void UFFXPhotoMode::SetFfxInterfaceShown(bool bShown)
{
    if (UFFXEffectStreamSubsystem* Effects = UWorld::GetSubsystem<UFFXEffectStreamSubsystem>(GetWorld())) Effects->SetInterfaceShown(bShown);
}

void UFFXPhotoMode::ResetCamera()
{
    if (Camera) Camera->Reset();
}

void UFFXPhotoMode::SetFieldOfView(float Degrees)
{
    if (Camera) Camera->SetFieldOfView(Degrees);
}

float UFFXPhotoMode::GetFieldOfView() const
{
    return Camera ? Camera->GetFieldOfView() : 0.0f;
}

TArray<FKey> UFFXPhotoMode::KeysOf(const TSoftObjectPtr<UInputAction>& Action, bool bGamepad) const
{
    TArray<FKey> Found;
    if (!InputMapping) return Found;
    for (const FEnhancedActionKeyMapping& Each : InputMapping->GetMappings())
    {
        if (Each.Action == Action.Get() && Each.Key.IsGamepadKey() == bGamepad) Found.Add(Each.Key);
    }
    return Found;
}

void UFFXPhotoMode::TakeScreenshot()
{
    FFXScreenshot::Take(*GetWorld(), [WeakThis = TWeakObjectPtr<UFFXPhotoMode>(this)](bool bSaved)
    {
        if (!WeakThis.IsValid()) return;
        if (!bSaved)
        {
            UFFXMenuSounds::Play(*WeakThis, EFFXMenuSound::Refused);
            return;
        }
        UFFXMenuSounds::Play(*WeakThis, WeakThis->ShutterSound);
        WeakThis->OnScreenshotSaved(FFXScreenshot::Folder());
    });
}

void UFFXPhotoMode::OnScreenshotSaved_Implementation(const FString& Folder)
{
}

void UFFXPhotoMode::ToggleOverlay()
{
    bOverlayShown = !bOverlayShown;
    ShowOverlay(bOverlayShown);
}

void UFFXPhotoMode::ShowOverlay(bool bShown)
{
    if (WidgetTree->RootWidget) WidgetTree->RootWidget->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UFFXPhotoMode::Leave()
{
    UFFXMenuSounds::Play(*this, EFFXMenuSound::Cancel);
    DeactivateWidget();
}
