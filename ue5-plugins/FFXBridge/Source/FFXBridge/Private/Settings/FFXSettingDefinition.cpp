#include "Settings/FFXSettingDefinition.h"

FFFXSettingValue FFFXSettingValue::OfBool(bool Value)
{
    FFFXSettingValue Result;
    Result.Bool = Value;
    return Result;
}

FFFXSettingValue FFFXSettingValue::OfNumber(double Value)
{
    FFFXSettingValue Result;
    Result.Number = Value;
    return Result;
}

FFFXSettingValue FFFXSettingValue::OfChoice(FName Value)
{
    FFFXSettingValue Result;
    Result.Choice = Value;
    return Result;
}

bool FFFXSettingDefinition::Accepts(const FFFXSettingValue& Value) const
{
    switch (Kind)
    {
    case EFFXSettingKind::Bool:
        return true;
    case EFFXSettingKind::Number:
        return FMath::IsFinite(Value.Number) && Value.Number >= Min && Value.Number <= Max;
    case EFFXSettingKind::Choice:
        return CanChoose(Value.Choice);
    }
    return false;
}

bool FFFXSettingDefinition::CanChoose(FName Id) const
{
    return Options.ContainsByPredicate([Id](const FFFXSettingOption& Option) { return Option.Id == Id && Option.bChoosable; });
}

FString FFFXSettingDefinition::Describe(const FFFXSettingValue& Value) const
{
    switch (Kind)
    {
    case EFFXSettingKind::Bool:
        return Value.Bool ? TEXT("true") : TEXT("false");
    case EFFXSettingKind::Number:
        return FString::SanitizeFloat(Value.Number);
    case EFFXSettingKind::Choice:
        return Value.Choice.ToString();
    }
    return FString();
}
