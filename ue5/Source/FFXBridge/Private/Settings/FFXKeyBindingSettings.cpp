#include "Settings/FFXKeyBindingSettings.h"

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputDeveloperSettings.h"
#include "EnhancedInputSubsystems.h"
#include "GameplayTagContainer.h"
#include "InputAction.h"
#include "Settings/FFXSettingsSubsystem.h"
#include "UserSettings/EnhancedInputUserSettings.h"

namespace
{
    const FName ControlsPage(TEXT("controls"));

    FName OwnerOf(const UInputAction* Action)
    {
        FString Root;
        if (!Action || !Action->GetPathName().RightChop(1).Split(TEXT("/"), &Root, nullptr) || Root == TEXT("Game"))
        {
            return UFFXSettingsSubsystem::CoreOwner;
        }
        return FName(Root);
    }
}

FFXKeyBindingSettings::FFXKeyBindingSettings(UGameInstance& InGameInstance)
    : GameInstance(InGameInstance)
{
    if (!GetDefault<UEnhancedInputDeveloperSettings>()->bEnableUserSettings)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: no key bindings can be changed: turn on Enhanced Input's Enable User Settings in Project Settings."));
    }
}

TArray<FFFXSettingDefinition> FFXKeyBindingSettings::GetSettings() const
{
    TArray<FFFXSettingDefinition> Settings;
    const UEnhancedInputUserSettings* Bindings = UserSettings();
    if (!Bindings) return Settings;

    for (const TPair<FName, FKeyMappingRow>& Row : Bindings->GetCurrentKeyProfile()->GetPlayerMappingRows())
    {
        const FPlayerKeyMapping* Mapping = KeyboardMapping(Row.Key);
        if (!Mapping) continue;

        FFFXSettingDefinition Setting;
        Setting.Key = Row.Key;
        Setting.Owner = OwnerOf(Mapping->GetAssociatedInputAction());
        Setting.Page = ControlsPage;
        Setting.Order = Settings.Num();
        Setting.DisplayName = Mapping->GetDisplayName();
        Setting.Kind = EFFXSettingKind::Key;
        Setting.Default = FFFXSettingValue::OfKey(Mapping->GetDefaultKey());
        Settings.Add(MoveTemp(Setting));
    }
    return Settings;
}

FFFXSettingValue FFXKeyBindingSettings::GetValue(FName Key) const
{
    const FPlayerKeyMapping* Mapping = KeyboardMapping(Key);
    return Mapping ? FFFXSettingValue::OfKey(Mapping->GetCurrentKey()) : FFFXSettingValue();
}

void FFXKeyBindingSettings::SetValue(FName Key, const FFFXSettingValue& Value)
{
    Pending.Add(Key, Value.Key);
}

void FFXKeyBindingSettings::Apply()
{
    UEnhancedInputUserSettings* Settings = UserSettings();
    if (!Settings)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the key bindings weren't changed: the player has no Enhanced Input user settings."));
        Pending.Reset();
        return;
    }

    for (const TPair<FName, FKey>& Each : Pending)
    {
        const FPlayerKeyMapping* Mapping = KeyboardMapping(Each.Key);
        if (!Mapping)
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s wasn't bound to %s: it has no keyboard binding any more."), *Each.Key.ToString(), *Each.Value.ToString());
            continue;
        }
        FMapPlayerKeyArgs Args;
        Args.MappingName = Each.Key;
        Args.Slot = Mapping->GetSlot();
        Args.NewKey = Each.Value;
        FGameplayTagContainer Failure;
        Settings->MapPlayerKey(Args, Failure);
        if (!Failure.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s wasn't bound to %s: %s."), *Each.Key.ToString(), *Each.Value.ToString(), *Failure.ToStringSimple());
        }
    }
    Pending.Reset();
    Settings->ApplySettings();
    Settings->AsyncSaveSettings();
}

UEnhancedInputUserSettings* FFXKeyBindingSettings::UserSettings() const
{
    const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GameInstance.GetFirstGamePlayer());
    return Input ? Input->GetUserSettings() : nullptr;
}

const FPlayerKeyMapping* FFXKeyBindingSettings::KeyboardMapping(FName MappingName) const
{
    const UEnhancedInputUserSettings* Settings = UserSettings();
    const FKeyMappingRow* Row = Settings ? Settings->GetCurrentKeyProfile()->FindKeyMappingRow(MappingName) : nullptr;
    if (!Row) return nullptr;
    const FPlayerKeyMapping* Found = nullptr;
    for (const FPlayerKeyMapping& Mapping : Row->Mappings)
    {
        if (FFFXSettingDefinition::IsKeyboardKey(Mapping.GetDefaultKey()) && (!Found || Mapping.GetSlot() < Found->GetSlot())) Found = &Mapping;
    }
    return Found;
}
