#include "Menu/FFXHudLayout.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameState/FFXSessionSubsystem.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXMenuInputSettings.h"
#include "Menu/FFXMenuKeys.h"

UFFXHudLayout::UFFXHudLayout(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bAutoActivate = true;
    // Bot: Not focusable, so CommonUI hands focus to the game viewport whenever this is the leaf-most active widget.
    SetIsFocusable(false);
}

void UFFXHudLayout::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    SetVisibility(ESlateVisibility::SelfHitTestInvisible);

    UFFXMenuInputSettings::AddMappingContext(GetOwningLocalPlayer());
    GetOwningLocalPlayer()->GetSubsystem<UFFXMenuKeys>()->Activate();
    if (const UInputAction* Pause = UFFXMenuInputSettings::Pause())
    {
        FBindUIActionArgs PauseAction(Pause, false, FSimpleDelegate::CreateUObject(this, &UFFXHudLayout::HandlePauseAction));
        PauseAction.InputMode = ECommonInputMode::Game;
        RegisterUIActionBinding(PauseAction);
    }
}

TOptional<FUIInputConfig> UFFXHudLayout::GetDesiredInputConfig() const
{
    // Bot: Not the project's IncludingInitialMouseDown default: under it CommonUI turns every Cross press into a mouse
    // click (FCommonAnalogCursor::CanReleaseMouseCapture), so FFX never gets it.
    return FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently);
}

void UFFXHudLayout::HandlePauseAction()
{
    if (UFFXSessionSubsystem* Session = GetWorld()->GetSubsystem<UFFXSessionSubsystem>()) Session->SetPaused(true);
}
