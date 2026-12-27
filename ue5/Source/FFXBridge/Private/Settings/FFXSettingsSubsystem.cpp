#include "Settings/FFXSettingsSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Settings/FFXAudioSettings.h"
#include "Mods/FFXModLoadOrder.h"
#include "Settings/FFXCoreSettings.h"
#include "Settings/FFXSettingEntry.h"
#include "Settings/FFXGameBindingSettings.h"
#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXKeyBindingSettings.h"
#include "Settings/FFXRegisteredSettings.h"
#include "Settings/FFXUpscalerSettings.h"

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

    UFFXGameUserSettings* UserSettings = UFFXGameUserSettings::GetFFXGameUserSettings();
    if (!UserSettings) return;

    AddSource(MakeShared<FFXCoreSettings>(*UserSettings));
    AddSource(MakeShared<FFXUpscalerSettings>(*UserSettings));
    AddSource(MakeShared<FFXAudioSettings>(*UserSettings));
    AddSource(MakeShared<FFXKeyBindingSettings>(*GetGameInstance()));
    AddSource(MakeShared<FFXGameBindingSettings>(*UserSettings, *GetGameInstance()));

    // Bot: A standalone game applies these as its engine starts; the editor doesn't for a play session.
    if (GIsEditor) UserSettings->ApplyNonResolutionSettings();
}

void UFFXSettingsSubsystem::AddSource(const TSharedRef<IFFXSettingSource>& Source)
{
    Sources.Add(Source);
}

bool UFFXSettingsSubsystem::RegisterSetting(FName Owner, const FFFXSettingDefinition& Definition)
{
    if (Owner.IsNone())
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: setting %s was registered without an owner."), *Definition.Key.ToString());
        return false;
    }

    FFFXSettingDefinition Owned = Definition;
    Owned.Owner = Owner;
    if (!IsValidDefinition(Owned)) return false;

    TSharedRef<FFXRegisteredSettings>* OwnersSettings = Registered.Find(Owner);
    if (!OwnersSettings)
    {
        OwnersSettings = &Registered.Add(Owner, MakeShared<FFXRegisteredSettings>(Owner));
        AddSource(*OwnersSettings);
    }
    (*OwnersSettings)->Add(Owned);
    return true;
}

TArray<FName> UFFXSettingsSubsystem::GetOwners() const
{
    TArray<FName> Owners;
    for (const TSharedRef<IFFXSettingSource>& Source : Sources)
    {
        if (!Source->GetOwner().IsNone())
        {
            Owners.AddUnique(Source->GetOwner());
            continue;
        }
        for (const FFFXSettingDefinition& Definition : Source->GetSettings()) Owners.AddUnique(Definition.Owner);
    }

    const FFXModLoadOrder LoadOrder = FFXModLoadOrder::Read();
    auto RankOf = [&Mods = LoadOrder.GetMods()](FName Owner)
    {
        if (Owner == CoreOwner) return -1;
        const int32 Index = Mods.IndexOfByKey(Owner.ToString());
        return Index == INDEX_NONE ? Mods.Num() : Index;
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
    for (const TSharedRef<IFFXSettingSource>& Source : Sources)
    {
        if (!Source->GetOwner().IsNone() && Source->GetOwner() != Owner) continue;
        for (FFFXSettingDefinition& Definition : Source->GetSettings())
        {
            Definition.Owner = OwnerOf(*Source, Definition);
            if (Definition.Owner == Owner) Settings.Add(MoveTemp(Definition));
        }
    }
    Settings.StableSort([](const FFFXSettingDefinition& A, const FFFXSettingDefinition& B) { return A.Order < B.Order; });
    return Settings;
}

TArray<UFFXSettingEntry*> UFFXSettingsSubsystem::GetEntriesOf(FName Owner)
{
    TArray<UFFXSettingEntry*> Entries;
    for (const FFFXSettingDefinition& Definition : GetSettingsOf(Owner)) Entries.Add(UFFXSettingEntry::Make(*this, Definition.Key));
    return Entries;
}

bool UFFXSettingsSubsystem::FindSetting(FName Key, FFFXSettingDefinition& Definition) const
{
    const TSharedPtr<IFFXSettingSource> Source = SourceOf(Key);
    if (!Source) return false;

    for (const FFFXSettingDefinition& Each : Source->GetSettings())
    {
        if (Each.Key != Key) continue;
        Definition = Each;
        Definition.Owner = OwnerOf(*Source, Each);
        return true;
    }
    return false;
}

FFFXSettingValue UFFXSettingsSubsystem::GetValue(FName Key) const
{
    if (const TSharedPtr<IFFXSettingSource> Source = SourceOf(Key)) return Source->GetValue(Key);

    UE_LOG(LogTemp, Error, TEXT("FFXBridge: no setting %s is registered."), *Key.ToString());
    return {};
}

bool UFFXSettingsSubsystem::IsAvailable(FName Key) const
{
    FFFXSettingDefinition Definition;
    if (!FindSetting(Key, Definition))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: no setting %s is registered."), *Key.ToString());
        return false;
    }

    if (Definition.IsDerived()) return false;
    const FFFXSettingCondition& Condition = Definition.AvailableWhen;
    return Condition.Key.IsNone() || Condition.Choices.Contains(GetChoice(Condition.Key));
}

bool UFFXSettingsSubsystem::SetValues(const TMap<FName, FFFXSettingValue>& Values)
{
    for (const TPair<FName, FFFXSettingValue>& Each : Values)
    {
        FFFXSettingDefinition Definition;
        if (!FindSetting(Each.Key, Definition))
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: no setting %s is registered."), *Each.Key.ToString());
            return false;
        }
        if (!Definition.Accepts(Each.Value))
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s doesn't accept %s."), *Each.Key.ToString(), *Definition.Describe(Each.Value));
            return false;
        }
    }

    TArray<TSharedPtr<IFFXSettingSource>> Changed;
    for (const TPair<FName, FFFXSettingValue>& Each : Values)
    {
        const TSharedPtr<IFFXSettingSource> Source = SourceOf(Each.Key);
        Source->SetValue(Each.Key, Each.Value);
        Changed.AddUnique(Source);
    }
    for (const TSharedPtr<IFFXSettingSource>& Source : Changed) Source->Apply();
    for (const TPair<FName, FFFXSettingValue>& Each : Values) OnSettingChanged.Broadcast(Each.Key);
    return true;
}

bool UFFXSettingsSubsystem::ResetToDefault(FName Key)
{
    FFFXSettingDefinition Definition;
    return SetValue(Key, FindSetting(Key, Definition) ? Definition.Default : FFFXSettingValue());
}

FName UFFXSettingsSubsystem::OwnerOf(const IFFXSettingSource& Source, const FFFXSettingDefinition& Definition)
{
    return Source.GetOwner().IsNone() ? Definition.Owner : Source.GetOwner();
}

TSharedPtr<IFFXSettingSource> UFFXSettingsSubsystem::SourceOf(FName Key) const
{
    const TSharedRef<IFFXSettingSource>* Source = Sources.FindByPredicate([Key](const TSharedRef<IFFXSettingSource>& Each) { return Each->Has(Key); });
    return Source ? TSharedPtr<IFFXSettingSource>(*Source) : nullptr;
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
    if (SourceOf(Definition.Key)) return Refuse(TEXT("another setting already has its key"));
    if (Definition.Kind == EFFXSettingKind::Number && Definition.Min > Definition.Max) return Refuse(TEXT("its Min is above its Max"));
    if (Definition.Kind == EFFXSettingKind::Choice && Definition.Options.IsEmpty()) return Refuse(TEXT("it has no options"));
    if (Definition.Kind == EFFXSettingKind::Key) return Refuse(TEXT("key bindings are Enhanced Input player-mappable keys, listed by the registry itself"));
    if (!Definition.Accepts(Definition.Default)) return Refuse(TEXT("its default isn't one of its values"));
    return true;
}
