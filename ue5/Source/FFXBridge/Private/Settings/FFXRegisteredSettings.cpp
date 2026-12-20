#include "Settings/FFXRegisteredSettings.h"

#include "Misc/ConfigCacheIni.h"

void FFXRegisteredSettings::Add(const FFFXSettingDefinition& Definition)
{
    FFFXSettingValue Value = Definition.Default;
    if (const TOptional<FFFXSettingValue> Saved = ReadSaved(Definition))
    {
        if (Definition.Accepts(*Saved))
        {
            Value = *Saved;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: saved %s (%s) is no longer allowed; it starts at its default."),
                *Definition.Key.ToString(), *Definition.Describe(*Saved));
        }
    }

    Settings.Add(Definition);
    Values.Add(Definition.Key, Value);
}

FFFXSettingValue FFXRegisteredSettings::GetValue(FName Key) const
{
    return Values.FindChecked(Key);
}

void FFXRegisteredSettings::SetValue(FName Key, const FFFXSettingValue& Value)
{
    const FFFXSettingDefinition* Definition = Settings.FindByPredicate([Key](const FFFXSettingDefinition& Each) { return Each.Key == Key; });
    check(Definition);

    Values.Add(Key, Value);
    GConfig->SetString(*Section(), *Key.ToString(), *Definition->Describe(Value), GGameUserSettingsIni);
}

void FFXRegisteredSettings::Apply()
{
    GConfig->Flush(false, GGameUserSettingsIni);
}

TOptional<FFFXSettingValue> FFXRegisteredSettings::ReadSaved(const FFFXSettingDefinition& Definition) const
{
    FString Saved;
    if (!GConfig->GetString(*Section(), *Definition.Key.ToString(), Saved, GGameUserSettingsIni)) return {};

    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool:
        if (Saved == TEXT("true") || Saved == TEXT("false")) return FFFXSettingValue::OfBool(Saved == TEXT("true"));
        break;
    case EFFXSettingKind::Number:
        if (Saved.IsNumeric()) return FFFXSettingValue::OfNumber(FCString::Atod(*Saved));
        break;
    case EFFXSettingKind::Choice:
        return FFFXSettingValue::OfChoice(FName(Saved));
    }

    UE_LOG(LogTemp, Warning, TEXT("FFXBridge: saved %s (%s) isn't a value of its kind; it starts at its default."),
        *Definition.Key.ToString(), *Saved);
    return {};
}

FString FFXRegisteredSettings::Section() const
{
    return TEXT("FFXSettings.") + Owner.ToString();
}
