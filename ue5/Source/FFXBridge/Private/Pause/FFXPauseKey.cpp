#include "Pause/FFXPauseKey.h"

#include "Blueprint/UserWidget.h"
#include "CommonGameViewportClient.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Menu/FFXMenuInputSettings.h"
#include "Pause/FFXPauseSubsystem.h"

bool FFXPauseKey::OwnsStart(const UFFXPauseSubsystem& Pause)
{
    return Pause.IsPaused() || Pause.IsFfxInPlay();
}

TArray<FKey> FFXPauseKey::OwnedKeys(const APlayerController& PlayerController, const UFFXPauseSubsystem& Pause)
{
    if (!OwnsStart(Pause)) return {};
    const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController.GetLocalPlayer());
    const UInputAction* PauseAction = UFFXMenuInputSettings::Pause();
    if (!Input || !PauseAction) return {};
    return Input->QueryKeysMappedToAction(PauseAction);
}

void FFXPauseKey::Follow(APlayerController& PlayerController, const UFFXPauseSubsystem& Pause)
{
    const bool bWanted = OwnsStart(Pause);
    if (UFFXHudLayout* Shown = HudLayout.Get(); Shown && (!bWanted || Shown->GetOwningPlayer() != &PlayerController))
    {
        Shown->DeactivateWidget();
        Shown->RemoveFromParent();
        HudLayout = nullptr;
    }
    if (bWanted && !HudLayout.IsValid())
    {
        if (!Cast<UCommonGameViewportClient>(PlayerController.GetWorld()->GetGameViewport()))
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: the pause keys can't pause: CommonUI can't route its input. The project's ")
                TEXT("DefaultEngine.ini needs GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient under [/Script/Engine.Engine]."));
        }
        HudLayout = CreateWidget<UFFXHudLayout>(&PlayerController, UFFXHudLayout::StaticClass());
        HudLayout->AddToViewport();
    }
}
