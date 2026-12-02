#include "Settings/FFXSettingsFiles.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

TOptional<FFFXSettingValue> FFXSettingsFiles::Read(const FFFXSettingDefinition& Definition)
{
    const TSharedRef<FJsonObject> File = FileOf(Definition.Owner);
    const FString Field = Definition.Key.ToString();
    if (!File->HasField(Field)) return {};

    bool Bool = false;
    double Number = 0.0;
    FString Choice;
    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool:
        if (File->TryGetBoolField(Field, Bool)) return FFFXSettingValue::OfBool(Bool);
        break;
    case EFFXSettingKind::Number:
        if (File->TryGetNumberField(Field, Number)) return FFFXSettingValue::OfNumber(Number);
        break;
    case EFFXSettingKind::Choice:
        if (File->TryGetStringField(Field, Choice)) return FFFXSettingValue::OfChoice(FName(Choice));
        break;
    }

    UE_LOG(LogTemp, Warning, TEXT("FFXBridge: %s in %s isn't a value of its kind; it starts at its default."),
        *Field, *PathOf(Definition.Owner));
    return {};
}

void FFXSettingsFiles::Write(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Value)
{
    const TSharedRef<FJsonObject> File = FileOf(Definition.Owner);
    const FString Field = Definition.Key.ToString();
    switch (Definition.Kind)
    {
    case EFFXSettingKind::Bool:
        File->SetBoolField(Field, Value.Bool);
        break;
    case EFFXSettingKind::Number:
        File->SetNumberField(Field, Value.Number);
        break;
    case EFFXSettingKind::Choice:
        File->SetStringField(Field, Value.Choice.ToString());
        break;
    }

    FString Json;
    const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
    FJsonSerializer::Serialize(File, Writer);
    const FString Path = PathOf(Definition.Owner);
    if (!FFileHelper::SaveStringToFile(Json, *Path))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: couldn't save %s; %s won't be kept."), *Path, *Field);
    }
}

FString FFXSettingsFiles::PathOf(FName Owner)
{
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("FFXSettings"), Owner.ToString() + TEXT(".json"));
}

TSharedRef<FJsonObject> FFXSettingsFiles::FileOf(FName Owner)
{
    if (const TSharedRef<FJsonObject>* Loaded = Files.Find(Owner)) return *Loaded;

    TSharedPtr<FJsonObject> File;
    FString Json;
    const FString Path = PathOf(Owner);
    if (FFileHelper::LoadFileToString(Json, *Path)
        && !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), File))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: %s isn't valid JSON; %s's settings start at their defaults."),
            *Path, *Owner.ToString());
    }
    if (!File.IsValid()) File = MakeShared<FJsonObject>();
    return Files.Add(Owner, File.ToSharedRef());
}
