#include "Settings/FFXGameBindingSettings.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Input/FFXKeyboardCodes.h"
#include "Input/FFXPadButtons.h"
#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

#define LOCTEXT_NAMESPACE "FFXGameBindingSettings"

namespace
{
    const FName KeyboardPage(TEXT("keyboard"));
    const FName ControllerPage(TEXT("controller"));

    FKey BindingKeyOf(EFFXBindingDevice Device, int32 Code)
    {
        return Device == EFFXBindingDevice::Keyboard ? FFXKeyboardCodes::KeyOf(Code) : FFXPadButtons::KeyOf(Code);
    }

    int32 CodeOf(EFFXBindingDevice Device, const FKey& Key)
    {
        if (!Key.IsValid()) return 0;
        return Device == EFFXBindingDevice::Keyboard ? FFXKeyboardCodes::CodeOf(Key) : FFXPadButtons::SemanticOf(Key);
    }

    TArray<FKey> KeysOf(EFFXBindingDevice Device, bool bCanBeEmpty)
    {
        TArray<FKey> Keys;
        if (Device == EFFXBindingDevice::Keyboard)
        {
            for (const FFXKeyboardCode& Each : FFXKeyboardCodes::All()) Keys.Add(Each.Key);
        }
        else
        {
            for (const FFXPadButtonKey& Each : FFXPadButtons::All()) Keys.Add(Each.Key);
        }
        if (bCanBeEmpty) Keys.Add(EKeys::Invalid);
        return Keys;
    }
}

FFXGameBindingSettings::FFXGameBindingSettings(UFFXGameUserSettings& InUserSettings, const UGameInstance& InGameInstance)
    : UserSettings(InUserSettings)
    , GameInstance(InGameInstance)
{
}

FName FFXGameBindingSettings::KeyOf(EFFXBindingDevice Device, int32 Slot)
{
    return FName(*FString::Printf(TEXT("ffx.%s.%d"), Device == EFFXBindingDevice::Keyboard ? TEXT("keyboard") : TEXT("controller"), Slot));
}

FName FFXGameBindingSettings::GetOwner() const
{
    return UFFXSettingsSubsystem::CoreOwner;
}

TArray<FFFXSettingDefinition> FFXGameBindingSettings::GetSettings() const
{
    TArray<FFFXSettingDefinition> Settings;
    for (const FFFXKeyBindingRow& Row : GetRows())
    {
        for (int32 Column = 0; Column < Row.Slots.Num(); ++Column)
        {
            const FFFXKeyBindingSlot& Slot = Row.Slots[Column];
            const bool bSecond = Column > 0;
            FFFXSettingDefinition Setting;
            Setting.Key = KeyOf(Row.Device, Slot.Slot);
            Setting.Page = Row.Device == EFFXBindingDevice::Keyboard ? KeyboardPage : ControllerPage;
            Setting.Order = Settings.Num();
            Setting.DisplayName = bSecond
                ? FText::Format(LOCTEXT("SecondKey", "{0} (second key)"), FText::FromString(Row.Label))
                : FText::FromString(Row.Label);
            Setting.Kind = EFFXSettingKind::Key;
            Setting.AcceptedKeys = KeysOf(Row.Device, bSecond);
            Setting.Default = FFFXSettingValue::OfKey(BindingKeyOf(Row.Device, Slot.DefaultCode));
            if (!bSecond && Row.Slots.IsValidIndex(1)) Setting.SecondKey = KeyOf(Row.Device, Row.Slots[1].Slot);
            Settings.Add(MoveTemp(Setting));
        }
    }
    return Settings;
}

bool FFXGameBindingSettings::Has(FName Key) const
{
    return FindSlot(Key).IsSet();
}

FFFXSettingValue FFXGameBindingSettings::GetValue(FName Key) const
{
    const TOptional<FBoundSlot> Found = FindSlot(Key);
    if (!Found) return {};

    const int32* Saved = UserSettings.GetFFXKeyBindings().Find(Found->Slot.Slot);
    return FFFXSettingValue::OfKey(BindingKeyOf(Found->Device, Saved ? *Saved : Found->Slot.DefaultCode));
}

void FFXGameBindingSettings::SetValue(FName Key, const FFFXSettingValue& Value)
{
    if (const TOptional<FBoundSlot> Found = FindSlot(Key))
    {
        UserSettings.SetFFXKeyBinding(Found->Slot.Slot, CodeOf(Found->Device, Value.Key), Found->Slot.DefaultCode);
    }
}

void FFXGameBindingSettings::Apply()
{
    UserSettings.SaveSettings();
    if (UFFXKeyBindingsSubsystem* Playing = PlayingBindings()) Playing->Apply();
}

UFFXKeyBindingsSubsystem* FFXGameBindingSettings::PlayingBindings() const
{
    const UWorld* World = GameInstance.GetWorld();
    return World ? World->GetSubsystem<UFFXKeyBindingsSubsystem>() : nullptr;
}

TArray<FFFXKeyBindingRow> FFXGameBindingSettings::GetRows() const
{
    const UFFXKeyBindingsSubsystem* Playing = PlayingBindings();
    return Playing ? Playing->GetRows() : TArray<FFFXKeyBindingRow>();
}

TOptional<FFXGameBindingSettings::FBoundSlot> FFXGameBindingSettings::FindSlot(FName Key) const
{
    for (const FFFXKeyBindingRow& Row : GetRows())
    {
        for (const FFFXKeyBindingSlot& Slot : Row.Slots)
        {
            if (KeyOf(Row.Device, Slot.Slot) == Key) return FBoundSlot{Row.Device, Slot};
        }
    }
    return {};
}

#undef LOCTEXT_NAMESPACE
