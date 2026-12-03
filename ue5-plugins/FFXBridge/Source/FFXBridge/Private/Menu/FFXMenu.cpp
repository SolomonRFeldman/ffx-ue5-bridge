#include "Menu/FFXMenu.h"

#include "Engine/World.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXUIActionTags.h"
#include "Pause/FFXPauseSubsystem.h"

void UFFXMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    RegisterUIActionBinding(FBindUIActionArgs(FUIActionTag::ConvertChecked(TAG_UI_ACTION_PAUSE), false, FSimpleDelegate::CreateUObject(this, &UFFXMenu::Resume)));
}

TOptional<FUIInputConfig> UFFXMenu::GetDesiredInputConfig() const
{
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

void UFFXMenu::Resume()
{
    if (UFFXPauseSubsystem* Pause = GetWorld()->GetSubsystem<UFFXPauseSubsystem>()) Pause->SetPaused(false);
}
