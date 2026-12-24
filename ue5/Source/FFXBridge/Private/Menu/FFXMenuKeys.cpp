#include "Menu/FFXMenuKeys.h"

#include "CommonInputSettings.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "ICommonInputModule.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Menu/FFXMenuInputSettings.h"
#include "Settings/FFXGameBindingSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

namespace
{
    // Bot: The FFX binding slots a menu action follows: an action's key, its second key and its pad button.
    struct FFollowedSlots
    {
        int32 Key;
        int32 SecondKey;
        int32 PadButton;

        TArray<FName, TInlineAllocator<3>> SettingKeys() const
        {
            return {
                FFXGameBindingSettings::KeyOf(EFFXBindingDevice::Keyboard, Key),
                FFXGameBindingSettings::KeyOf(EFFXBindingDevice::Keyboard, SecondKey),
                FFXGameBindingSettings::KeyOf(EFFXBindingDevice::Pad, PadButton)};
        }
    };

    constexpr FFollowedSlots Confirm{4, 53, 18};
    constexpr FFollowedSlots Cancel{5, 54, 19};
    constexpr FFollowedSlots ChangeCharacterLeft{8, 57, 22};
    constexpr FFollowedSlots ChangeCharacterRight{10, 59, 24};
}

void UFFXMenuKeys::Activate()
{
    UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    UFFXSettingsSubsystem* Settings = UGameInstance::GetSubsystem<UFFXSettingsSubsystem>(GetLocalPlayer()->GetGameInstance());
    if (!Input || !Settings)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menus' keys are missing: the player has no Enhanced Input or the game no settings registry."));
        return;
    }

    if (!Context) Context = NewObject<UInputMappingContext>(this);
    Settings->OnSettingChanged.AddUniqueDynamic(this, &UFFXMenuKeys::HandleSettingChanged);
    MapKeys();
    if (!Input->HasMappingContext(Context)) Input->AddMappingContext(Context, 0);
}

void UFFXMenuKeys::SetCancelKeysGoBack(bool bGoBack)
{
    bCancelKeysGoBack = bGoBack;
    if (Context) MapKeys();
}

void UFFXMenuKeys::HandleSettingChanged(FName Key)
{
    for (const FFollowedSlots& Slots : {Confirm, Cancel, ChangeCharacterLeft, ChangeCharacterRight})
    {
        if (!Slots.SettingKeys().Contains(Key)) continue;
        MapKeys();
        return;
    }
}

void UFFXMenuKeys::MapKeys()
{
    const UCommonInputSettings& CommonInput = ICommonInputModule::GetSettings();
    const TPair<const UInputAction*, FFollowedSlots> Actions[] = {
        {CommonInput.GetEnhancedInputClickAction(), Confirm},
        {CommonInput.GetEnhancedInputBackAction(), Cancel},
        {UFFXMenuInputSettings::PreviousTab(), ChangeCharacterLeft},
        {UFFXMenuInputSettings::NextTab(), ChangeCharacterRight}};

    const UFFXSettingsSubsystem& Settings = *UGameInstance::GetSubsystem<UFFXSettingsSubsystem>(GetLocalPlayer()->GetGameInstance());
    Context->UnmapAll();
    for (const TPair<const UInputAction*, FFollowedSlots>& Each : Actions)
    {
        if (!Each.Key) continue;
        for (const FName& SettingKey : Each.Value.SettingKeys())
        {
            const FKey Key = Settings.GetValue(SettingKey).Key;
            const bool bLeftOut = !bCancelKeysGoBack && Each.Key == CommonInput.GetEnhancedInputBackAction() && !Key.IsGamepadKey();
            if (Key.IsValid() && !bLeftOut) Context->MapKey(Each.Key, Key);
        }
    }
}
