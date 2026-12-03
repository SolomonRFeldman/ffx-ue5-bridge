#include "Menu/FFXHudLayout.h"

#include "Engine/World.h"
#include "GameFramework/InputSettings.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXUIActionTags.h"
#include "Pause/FFXPauseSubsystem.h"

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

    FBindUIActionArgs PauseAction(FUIActionTag::ConvertChecked(TAG_UI_ACTION_PAUSE), false, FSimpleDelegate::CreateUObject(this, &UFFXHudLayout::HandlePauseAction));
    PauseAction.InputMode = ECommonInputMode::Game;
    RegisterUIActionBinding(PauseAction);
}

TOptional<FUIInputConfig> UFFXHudLayout::GetDesiredInputConfig() const
{
    return FUIInputConfig(ECommonInputMode::Game, GetDefault<UInputSettings>()->DefaultViewportMouseCaptureMode);
}

void UFFXHudLayout::HandlePauseAction()
{
    if (UFFXPauseSubsystem* Pause = GetWorld()->GetSubsystem<UFFXPauseSubsystem>()) Pause->SetPaused(true);
}
