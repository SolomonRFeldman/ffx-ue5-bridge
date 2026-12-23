#include "Settings/FFXSettingEntry.h"

#include "Input/FFXKeyNames.h"
#include "Settings/FFXSettingsSubsystem.h"

#define LOCTEXT_NAMESPACE "FFXSettingEntry"

UFFXSettingEntry* UFFXSettingEntry::Make(UFFXSettingsSubsystem& Registry, FName Key)
{
    UFFXSettingEntry* Entry = NewObject<UFFXSettingEntry>(&Registry);
    Entry->Key = Key;
    return Entry;
}

FFFXSettingValue UFFXSettingEntry::Stepped(const FFFXSettingDefinition& Definition, const FFFXSettingValue& From, const FFFXSettingValue& Applied, int32 Direction)
{
    FFFXSettingValue Next = From;
    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool:
        Next.Bool = !Next.Bool;
        break;
    case EFFXSettingKind::Number:
    {
        const double Increment = Definition.Step > 0.0 ? Definition.Step : (Definition.Max - Definition.Min) / 20.0;
        Next.Number = FMath::Clamp(Next.Number + Direction * Increment, Definition.Min, Definition.Max);
        break;
    }
    case EFFXSettingKind::Choice:
    {
        int32 Index = Definition.Options.IndexOfByPredicate([&Next](const FFFXSettingOption& Each) { return Each.Id == Next.Choice; });
        for (Index += Direction; Definition.Options.IsValidIndex(Index); Index += Direction)
        {
            const FFFXSettingOption& Option = Definition.Options[Index];
            if (!Option.bChoosable && Option.Id != Applied.Choice) continue;
            Next.Choice = Option.Id;
            break;
        }
        break;
    }
    case EFFXSettingKind::Key:
        break;
    }
    return Next;
}

bool UFFXSettingEntry::SameValue(const FFFXSettingDefinition& Definition, const FFFXSettingValue& A, const FFFXSettingValue& B)
{
    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool: return A.Bool == B.Bool;
    case EFFXSettingKind::Number: return FMath::IsNearlyEqual(A.Number, B.Number);
    case EFFXSettingKind::Choice: return A.Choice == B.Choice;
    case EFFXSettingKind::Key: return A.Key == B.Key;
    }
    return false;
}

FText UFFXSettingEntry::ValueText(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Value)
{
    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool:
        return Value.Bool ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off");
    case EFFXSettingKind::Number:
        return Definition.Units.IsEmpty()
            ? FText::AsNumber(Value.Number)
            : FText::Format(LOCTEXT("NumberWithUnits", "{0} {1}"), FText::AsNumber(Value.Number), Definition.Units);
    case EFFXSettingKind::Choice:
    {
        const FFFXSettingOption* Option = Definition.Options.FindByPredicate([&Value](const FFFXSettingOption& Each) { return Each.Id == Value.Choice; });
        return Option ? Option->Label : FText::FromName(Value.Choice);
    }
    case EFFXSettingKind::Key:
        return Value.Key.IsValid() ? FFXKeyNames::NameOf(Value.Key) : LOCTEXT("NoKey", "None");
    }
    return FText::GetEmpty();
}

UFFXSettingsSubsystem& UFFXSettingEntry::Registry() const
{
    return *CastChecked<UFFXSettingsSubsystem>(GetOuter());
}

FFFXSettingDefinition UFFXSettingEntry::GetDefinition() const
{
    FFFXSettingDefinition Definition;
    if (!Registry().FindSetting(Key, Definition)) UE_LOG(LogTemp, Error, TEXT("FFXBridge: no setting %s is registered."), *Key.ToString());
    return Definition;
}

FFFXSettingValue UFFXSettingEntry::GetValue() const
{
    return Registry().GetValue(Key);
}

bool UFFXSettingEntry::IsAvailable() const
{
    return Registry().IsAvailable(Key);
}

FText UFFXSettingEntry::TextOf(const FFFXSettingValue& Value) const
{
    return ValueText(GetDefinition(), Value);
}

FFFXSettingValue UFFXSettingEntry::GetStepped(const FFFXSettingValue& From, int32 Direction) const
{
    return Stepped(GetDefinition(), From, GetValue(), Direction);
}

bool UFFXSettingEntry::SetValue(const FFFXSettingValue& Value)
{
    if (!IsAvailable())
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: setting %s is unavailable, so it keeps its value."), *Key.ToString());
        return false;
    }
    return Registry().SetValue(Key, Value);
}

bool UFFXSettingEntry::Step(int32 Direction)
{
    const FFFXSettingDefinition Definition = GetDefinition();
    const FFFXSettingValue Current = GetValue();
    const FFFXSettingValue Next = Stepped(Definition, Current, Current, Direction);
    return !SameValue(Definition, Next, Current) && SetValue(Next);
}

#undef LOCTEXT_NAMESPACE
