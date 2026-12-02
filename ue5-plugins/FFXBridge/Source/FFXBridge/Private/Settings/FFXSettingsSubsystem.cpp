#include "Settings/FFXSettingsSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Mods/FFXModLoadOrder.h"
#include "Settings/FFXCoreSettings.h"

const FName UFFXSettingsSubsystem::CoreOwner(TEXT("Core"));

UFFXSettingsSubsystem* UFFXSettingsSubsystem::Get(const UObject* WorldContextObject)
{
    const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
    const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    return GameInstance ? GameInstance->GetSubsystem<UFFXSettingsSubsystem>() : nullptr;
}

void UFFXSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    Core = NewObject<UFFXCoreSettings>(this);
    Core->Register(*this);
}

bool UFFXSettingsSubsystem::RegisterSetting(FName Owner, const FFFXSettingDefinition& Definition)
{
    if (Owner.IsNone())
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: setting %s was registered without an owner."), *Definition.Key.ToString());
        return false;
    }

    FEntry Entry{ Definition, Definition.Default };
    Entry.Definition.Owner = Owner;
    if (!IsValidDefinition(Entry.Definition)) return false;

    if (const TOptional<FFFXSettingValue> Saved = Files.Read(Entry.Definition))
    {
        if (Entry.Definition.Accepts(*Saved))
        {
            Entry.Value = *Saved;
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: saved %s (%s) is no longer allowed; it starts at its default."),
                *Definition.Key.ToString(), *Entry.Definition.Describe(*Saved));
        }
    }

    Entries.Add(Definition.Key, MoveTemp(Entry));
    RegistrationOrder.Add(Definition.Key);
    return true;
}

TArray<FName> UFFXSettingsSubsystem::GetOwners() const
{
    TArray<FName> Owners;
    for (const FName& Key : RegistrationOrder) Owners.AddUnique(Entries[Key].Definition.Owner);

    const TArray<FString>& LoadOrder = FFXModLoadOrder::Read().GetMods();
    auto RankOf = [&LoadOrder](FName Owner)
    {
        if (Owner == CoreOwner) return -1;
        const int32 Index = LoadOrder.IndexOfByKey(Owner.ToString());
        return Index == INDEX_NONE ? LoadOrder.Num() : Index;
    };
    Owners.Sort([&RankOf](FName A, FName B)
    {
        const int32 RankA = RankOf(A);
        const int32 RankB = RankOf(B);
        return RankA != RankB ? RankA < RankB : A.LexicalLess(B);
    });
    return Owners;
}

TArray<FFFXSettingDefinition> UFFXSettingsSubsystem::GetSettingsOf(FName Owner) const
{
    TArray<FFFXSettingDefinition> Settings;
    for (const FName& Key : RegistrationOrder)
    {
        const FFFXSettingDefinition& Definition = Entries[Key].Definition;
        if (Definition.Owner == Owner) Settings.Add(Definition);
    }
    Settings.StableSort([](const FFFXSettingDefinition& A, const FFFXSettingDefinition& B) { return A.Order < B.Order; });
    return Settings;
}

bool UFFXSettingsSubsystem::FindSetting(FName Key, FFFXSettingDefinition& Definition) const
{
    const FEntry* Entry = Entries.Find(Key);
    if (!Entry) return false;
    Definition = Entry->Definition;
    return true;
}

FFFXSettingValue UFFXSettingsSubsystem::GetValue(FName Key) const
{
    if (const FEntry* Entry = Entries.Find(Key)) return Entry->Value;

    UE_LOG(LogTemp, Error, TEXT("FFXBridge: no setting %s is registered."), *Key.ToString());
    return {};
}

bool UFFXSettingsSubsystem::IsAvailable(FName Key) const
{
    const FEntry* Entry = Entries.Find(Key);
    if (!Entry)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: no setting %s is registered."), *Key.ToString());
        return false;
    }

    const FFFXSettingCondition& Condition = Entry->Definition.AvailableWhen;
    return Condition.Key.IsNone() || Condition.Choices.Contains(GetChoice(Condition.Key));
}

bool UFFXSettingsSubsystem::SetValue(FName Key, const FFFXSettingValue& Value)
{
    FEntry* Entry = Entries.Find(Key);
    if (!Entry)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: no setting %s is registered."), *Key.ToString());
        return false;
    }
    if (!Entry->Definition.Accepts(Value))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s doesn't accept %s."), *Key.ToString(), *Entry->Definition.Describe(Value));
        return false;
    }

    Entry->Value = Value;
    Files.Write(Entry->Definition, Value);
    OnSettingChanged.Broadcast(Key);
    return true;
}

bool UFFXSettingsSubsystem::ResetToDefault(FName Key)
{
    const FEntry* Entry = Entries.Find(Key);
    return SetValue(Key, Entry ? Entry->Definition.Default : FFFXSettingValue());
}

bool UFFXSettingsSubsystem::IsValidDefinition(const FFFXSettingDefinition& Definition) const
{
    const FString Key = Definition.Key.ToString();
    auto Refuse = [&Key](const TCHAR* Why)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: setting %s wasn't registered: %s."), *Key, Why);
        return false;
    };

    if (Definition.Key.IsNone()) return Refuse(TEXT("it has no key"));
    if (Entries.Contains(Definition.Key)) return Refuse(TEXT("another setting already has its key"));
    if (Definition.Kind == EFFXSettingKind::Number && Definition.Min > Definition.Max) return Refuse(TEXT("its Min is above its Max"));
    if (Definition.Kind == EFFXSettingKind::Choice && Definition.Options.IsEmpty()) return Refuse(TEXT("it has no options"));
    if (!Definition.Accepts(Definition.Default)) return Refuse(TEXT("its default isn't one of its values"));
    return true;
}
