#include "EffectCatalog/FFXSpellCatalog.h"

#if WITH_EDITOR

#include "CharacterExtract/FFXExtractPaths.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    constexpr int32 SpellCatalogVersion = 1;
}

bool FFFXSpellCatalog::Load(FFFXSpellCatalog& Out, FString& OutProblem)
{
    Out = FFFXSpellCatalog();

    const FString Path = FFXExtractPaths::SpellCatalog();
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *Path))
    {
        OutProblem = FString::Printf(TEXT("No spell catalog yet: run Dump FFX with the game open (%s)."), *Path);
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
    {
        OutProblem = FString::Printf(TEXT("%s is not JSON; run Dump FFX again."), *Path);
        return false;
    }
    if (Root->GetIntegerField(TEXT("version")) != SpellCatalogVersion)
    {
        OutProblem = FString::Printf(TEXT("%s is catalog version %d, this editor reads %d; run Dump FFX with this mod build."),
                                     *Path, Root->GetIntegerField(TEXT("version")), SpellCatalogVersion);
        return false;
    }

    for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("spells")))
    {
        const TSharedPtr<FJsonObject> Spell = Value->AsObject();
        FFFXCatalogSpell& Entry = Out.Spells.AddDefaulted_GetRef();
        Entry.MagicId  = Spell->GetIntegerField(TEXT("magicId"));
        Entry.Group    = Spell->GetStringField(TEXT("group"));
        Spell->TryGetStringArrayField(TEXT("names"), Entry.Names);
        Entry.bHasFile = Spell->GetBoolField(TEXT("hasFile"));
    }

    Root->TryGetStringArrayField(TEXT("unresolved"), Out.Unresolved);
    return true;
}

#endif
