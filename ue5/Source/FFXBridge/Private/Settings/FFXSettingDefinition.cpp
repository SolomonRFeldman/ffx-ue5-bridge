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

FFFXSettingValue FFFXSettingValue::OfKey(const FKey& Value)
{
    FFFXSettingValue Result;
    Result.Key = Value;
    return Result;
}

bool FFFXSettingDefinition::Accepts(const FFFXSettingValue& Value) const
{
    if (IsDerived()) return false;
    switch (Kind)
    {
    case EFFXSettingKind::Bool:
        return true;
    case EFFXSettingKind::Number:
        return FMath::IsFinite(Value.Number) && Value.Number >= Min && Value.Number <= Max;
    case EFFXSettingKind::Choice:
        return CanChoose(Value.Choice);
    case EFFXSettingKind::Key:
        return AcceptedKeys.IsEmpty() ? IsKeyboardKey(Value.Key) : AcceptedKeys.Contains(Value.Key);
    }
    return false;
}

double FFFXSettingDefinition::Snapped(double Number) const
{
    return FMath::Clamp(Min + FMath::GridSnap(Number - Min, Increment()), Min, Max);
}

bool FFFXSettingDefinition::IsKeyboardKey(const FKey& Key)
{
    return Key.IsValid() && !Key.IsMouseButton() && !Key.IsAnalog() && !Key.IsGamepadKey();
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
    case EFFXSettingKind::Key:
        return Value.Key.ToString();
    }
    return FString();
}
