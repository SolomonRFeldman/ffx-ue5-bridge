#include "Menu/FFXMenuInputSettings.h"

#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputMappingContext.h"

namespace
{
    const UInputAction* LoadAction(const TSoftObjectPtr<UInputAction>& Action, const TCHAR* Name)
    {
        const UInputAction* Loaded = Action.LoadSynchronous();
        if (!Loaded) UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menus have no %s action: set it under Project Settings > FFX Menu Input."), Name);
        return Loaded;
    }
}

void UFFXMenuInputSettings::AddMappingContext(const ULocalPlayer* LocalPlayer)
{
    UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
    const UInputMappingContext* Context = GetDefault<UFFXMenuInputSettings>()->MappingContext.LoadSynchronous();
    if (!Input || !Context)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menus' keys are missing: set a mapping context under Project Settings > FFX Menu Input."));
        return;
    }
    if (!Input->HasMappingContext(Context)) Input->AddMappingContext(Context, 0);
}

const UInputAction* UFFXMenuInputSettings::Pause()
{
    return LoadAction(GetDefault<UFFXMenuInputSettings>()->PauseAction, TEXT("Pause"));
}

const UInputAction* UFFXMenuInputSettings::Apply()
{
    return LoadAction(GetDefault<UFFXMenuInputSettings>()->ApplyAction, TEXT("Apply"));
}

const UInputAction* UFFXMenuInputSettings::Revert()
{
    return LoadAction(GetDefault<UFFXMenuInputSettings>()->RevertAction, TEXT("Revert"));
}

const UInputAction* UFFXMenuInputSettings::Reset()
{
    return LoadAction(GetDefault<UFFXMenuInputSettings>()->ResetAction, TEXT("Reset"));
}

const UInputAction* UFFXMenuInputSettings::NextTab()
{
    return LoadAction(GetDefault<UFFXMenuInputSettings>()->NextTabAction, TEXT("Next Tab"));
}

const UInputAction* UFFXMenuInputSettings::PreviousTab()
{
    return LoadAction(GetDefault<UFFXMenuInputSettings>()->PreviousTabAction, TEXT("Previous Tab"));
}
