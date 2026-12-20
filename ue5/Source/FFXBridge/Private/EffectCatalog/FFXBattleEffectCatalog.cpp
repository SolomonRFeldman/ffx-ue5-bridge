#include "EffectCatalog/FFXBattleEffectCatalog.h"

#if WITH_EDITOR

#include "CharacterExtract/FFXExtractPaths.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
    constexpr int32 BattleEffectCatalogVersion = 2;
    const TCHAR* SeenKey = TEXT("seen");

    FString SeenPath()
    {
        return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("FFXBridge"), TEXT("SeenBattleEffects.json"));
    }

    TArray<FString> Strings(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field)
    {
        TArray<FString> Out;
        Object->TryGetStringArrayField(Field, Out);
        return Out;
    }

    bool ReadRole(const FString& Name, EFFXBattleEffectRole& OutRole)
    {
        const int64 Value = StaticEnum<EFFXBattleEffectRole>()->GetValueByNameString(Name);
        if (Value == INDEX_NONE) return false;
        OutRole = static_cast<EFFXBattleEffectRole>(Value);
        return true;
    }

    bool ReadEffects(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, TArray<FFFXCatalogBattleEffect>& Out, FString& OutProblem)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values;
        if (!Object->TryGetArrayField(Field, Values)) { OutProblem = FString::Printf(TEXT("it has no %s"), Field); return false; }

        for (const TSharedPtr<FJsonValue>& Value : *Values)
        {
            const TSharedPtr<FJsonObject> Effect = Value->AsObject();
            FFFXCatalogBattleEffect& Entry = Out.AddDefaulted_GetRef();
            if (!ReadRole(Effect->GetStringField(TEXT("role")), Entry.Role))
            {
                OutProblem = FString::Printf(TEXT("it has a role '%s' this editor doesn't know"), *Effect->GetStringField(TEXT("role")));
                return false;
            }
            Entry.EffNo    = Effect->GetIntegerField(TEXT("effNo"));
            Entry.Origin   = Effect->GetStringField(TEXT("origin"));
            Entry.Name     = Effect->GetStringField(TEXT("name"));
            Entry.PlayedBy = Strings(Effect, TEXT("playedBy"));
            Entry.bDrawsPerTarget = Effect->GetBoolField(TEXT("drawsPerTarget"));
        }
        return true;
    }
}

bool FFFXBattleEffectCatalog::Load(FFFXBattleEffectCatalog& Out, FString& OutProblem)
{
    Out = FFFXBattleEffectCatalog();

    const FString Path = FFXExtractPaths::BattleEffectCatalog();
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *Path))
    {
        OutProblem = FString::Printf(TEXT("No effect catalog yet: run Dump FFX with the game open (%s)."), *Path);
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
    {
        OutProblem = FString::Printf(TEXT("%s is not JSON; run Dump FFX again."), *Path);
        return false;
    }
    if (Root->GetIntegerField(TEXT("version")) != BattleEffectCatalogVersion)
    {
        OutProblem = FString::Printf(TEXT("%s is catalog version %d, this editor reads %d; run Dump FFX with this mod build."),
                                     *Path, Root->GetIntegerField(TEXT("version")), BattleEffectCatalogVersion);
        return false;
    }

    FString Problem;
    if (!ReadEffects(Root, TEXT("everyModel"), Out.EveryModel, Problem))
    {
        OutProblem = FString::Printf(TEXT("%s: %s."), *Path, *Problem);
        return false;
    }

    for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("models")))
    {
        const TSharedPtr<FJsonObject> Model = Value->AsObject();
        FFFXCatalogEffectModel& Entry = Out.Models.AddDefaulted_GetRef();
        Entry.ModelId = static_cast<uint16>(Model->GetIntegerField(TEXT("modelId")));
        Entry.Group   = Model->GetStringField(TEXT("group"));
        Entry.Names   = Strings(Model, TEXT("names"));
        if (!ReadEffects(Model, TEXT("effects"), Entry.Effects, Problem))
        {
            OutProblem = FString::Printf(TEXT("%s, model 0x%04X: %s."), *Path, Entry.ModelId, *Problem);
            return false;
        }
    }

    for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("battleCommon")))
    {
        const TSharedPtr<FJsonObject> Common = Value->AsObject();
        FFFXCatalogCommonEffect& Entry = Out.BattleCommon.AddDefaulted_GetRef();
        Entry.EffNo = Common->GetIntegerField(TEXT("effNo"));
        Entry.Names = Strings(Common, TEXT("names"));
        Entry.bDrawsPerTarget = Common->GetBoolField(TEXT("drawsPerTarget"));
    }

    Out.Unresolved = Strings(Root, TEXT("unresolved"));
    return true;
}

void FFFXSeenBattleEffects::Load()
{
    Identities.Reset();

    FString Text;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Text, *SeenPath())) return;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("[effect-catalog] %s is not JSON; the effects seen in battle start over."), *SeenPath());
        return;
    }

    const TArray<TSharedPtr<FJsonValue>>* Values;
    if (!Root->TryGetArrayField(SeenKey, Values)) return;
    for (const TSharedPtr<FJsonValue>& Value : *Values) Identities.Add(static_cast<int32>(Value->AsNumber()));
}

bool FFFXSeenBattleEffects::Add(int32 Identity)
{
    bool bAlreadySeen = false;
    Identities.Add(Identity, &bAlreadySeen);
    if (bAlreadySeen) return false;

    Save();
    return true;
}

void FFFXSeenBattleEffects::Save() const
{
    TArray<int32> Sorted = Identities.Array();
    Sorted.Sort();

    TArray<TSharedPtr<FJsonValue>> Values;
    for (const int32 Identity : Sorted) Values.Add(MakeShared<FJsonValueNumber>(Identity));

    const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetArrayField(SeenKey, Values);

    FString Text;
    FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Text));
    if (!FFileHelper::SaveStringToFile(Text, *SeenPath()))
    {
        UE_LOG(LogTemp, Error, TEXT("[effect-catalog] could not save %s."), *SeenPath());
    }
}

#endif
