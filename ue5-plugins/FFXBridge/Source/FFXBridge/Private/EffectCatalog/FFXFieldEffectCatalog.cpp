#include "EffectCatalog/FFXFieldEffectCatalog.h"

#if WITH_EDITOR

#include "CharacterExtract/FFXExtractPaths.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Replacement/FFXFieldEffectDefinition.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    constexpr int32 FieldEffectCatalogVersion = 2;

    bool ReadDefinition(const FString& Path, const FString& Text, uint64& OutDefinition, FString& OutProblem)
    {
        if (FFXFieldEffectDefinition::TryParse(Text, OutDefinition)) return true;
        OutProblem = FString::Printf(TEXT("%s lists definition '%s', not 16 hex digits; run Dump FFX again"), *Path, *Text);
        return false;
    }
}

bool FFFXFieldEffectCatalog::Load(FFFXFieldEffectCatalog& Out, FString& OutProblem)
{
    Out = FFFXFieldEffectCatalog();

    const FString Path = FFXExtractPaths::FieldEffectCatalog();
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *Path))
    {
        OutProblem = FString::Printf(TEXT("no field effect catalog yet: run Dump FFX with the game open (%s)"), *Path);
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
    {
        OutProblem = FString::Printf(TEXT("%s is not JSON; run Dump FFX again"), *Path);
        return false;
    }
    if (Root->GetIntegerField(TEXT("version")) != FieldEffectCatalogVersion)
    {
        OutProblem = FString::Printf(TEXT("%s is catalog version %d, this editor reads %d; run Dump FFX with this mod build"),
                                     *Path, Root->GetIntegerField(TEXT("version")), FieldEffectCatalogVersion);
        return false;
    }

    for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("levels")))
    {
        const TSharedPtr<FJsonObject> Level = Value->AsObject();
        FFFXCatalogFieldLevel& Entry = Out.Levels.AddDefaulted_GetRef();
        Entry.Level = Level->GetStringField(TEXT("level"));
        for (const TSharedPtr<FJsonValue>& Definition : Level->GetArrayField(TEXT("entries")))
        {
            if (!ReadDefinition(Path, Definition->AsString(), Entry.Entries.AddDefaulted_GetRef(), OutProblem)) return false;
        }
        for (const TSharedPtr<FJsonValue>& Models : Level->GetArrayField(TEXT("models")))
        {
            TArray<FString>& Names = Entry.EntryModels.AddDefaulted_GetRef();
            for (const TSharedPtr<FJsonValue>& Model : Models->AsArray()) Names.Add(Model->AsString());
        }
        if (Entry.EntryModels.Num() != Entry.Entries.Num())
        {
            OutProblem = FString::Printf(TEXT("%s lists %d entries but models for %d in %s; run Dump FFX again"),
                                         *Path, Entry.Entries.Num(), Entry.EntryModels.Num(), *Entry.Level);
            return false;
        }
    }

    for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("definitions")))
    {
        const TSharedPtr<FJsonObject> Effect = Value->AsObject();
        FFFXCatalogFieldEffect Entry;
        if (!ReadDefinition(Path, Effect->GetStringField(TEXT("definition")), Entry.Definition, OutProblem)) return false;
        Entry.Kind = Effect->GetStringField(TEXT("kind"));
        Effect->TryGetStringArrayField(TEXT("levels"), Entry.Levels);
        for (const TSharedPtr<FJsonValue>& Model : Effect->GetArrayField(TEXT("models")))
        {
            const TSharedPtr<FJsonObject> Attached = Model->AsObject();
            Entry.Models.Emplace(Attached->GetStringField(TEXT("model")), Attached->GetIntegerField(TEXT("levels")));
        }
        Out.Definitions.Add(Entry.Definition, MoveTemp(Entry));
    }

    Root->TryGetStringArrayField(TEXT("unresolved"), Out.Unresolved);
    return true;
}

#endif
