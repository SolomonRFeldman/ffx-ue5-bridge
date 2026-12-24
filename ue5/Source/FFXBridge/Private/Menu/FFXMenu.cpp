#include "Menu/FFXMenu.h"

#include "Engine/World.h"
#include "Input/CommonUIInputTypes.h"
#include "Menu/FFXMenuInputSettings.h"
#include "Pause/FFXPauseSubsystem.h"

UFFXMenu::UFFXMenu(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bIsBackHandler = true;
}

void UFFXMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (const UInputAction* Pause = UFFXMenuInputSettings::Pause())
    {
        RegisterUIActionBinding(FBindUIActionArgs(Pause, false, FSimpleDelegate::CreateUObject(this, &UFFXMenu::HandlePauseAction)));
    }
}

TOptional<FUIInputConfig> UFFXMenu::GetDesiredInputConfig() const
{
    return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

bool UFFXMenu::NativeOnHandleBackAction()
{
    if (!bIsBackHandler) return false;
    if (!BP_OnHandleBackAction()) Resume();
    return true;
}

void UFFXMenu::Resume()
{
    if (UFFXPauseSubsystem* Pause = GetWorld()->GetSubsystem<UFFXPauseSubsystem>()) Pause->SetPaused(false);
}
