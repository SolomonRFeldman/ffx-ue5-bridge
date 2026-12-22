#include "StandIns/FFXStandInSummary.h"

#include "AssetRegistry/AssetData.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "GameFramework/Actor.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "StandIns/FFXDefaultParts.h"
#include "StandIns/FFXStandIn.h"

#if WITH_EDITOR
#include "Engine/Blueprint.h"
#include "UObject/AssetRegistryTagsContext.h"
#endif

const FName FFXStandInSummary::Tag(TEXT("FFXStandIn"));

namespace
{
    const TCHAR* StandInClaimsField     = TEXT("claims");
    const TCHAR* StandInClaimsOnlyField = TEXT("claimsOnly");

    bool IsStandIn(const UObject& Part) { return Part.GetClass()->ImplementsInterface(UFFXStandIn::StaticClass()); }

    bool ShowsNothing(const UObject& Part)
    {
        const UActorComponent* Component = Cast<UActorComponent>(&Part);
        return !Component || IsStandIn(Part) || Component->IsEditorOnly() || Component->GetClass() == USceneComponent::StaticClass();
    }

    template <typename T>
    void AppendUnique(TArray<T>& Into, const TArray<T>& From)
    {
        for (const T& Each : From) Into.AddUnique(Each);
    }
}

TOptional<FFXStandInSummary> FFXStandInSummary::Of(const UClass& ActorClass)
{
    TOptional<FFXStandInSummary> Summary;
    bool bShowsSomething = false;
    bool bMixesRoles = false;
    FFXDefaultParts::ForEach(ActorClass, [&Summary, &bShowsSomething, &bMixesRoles](const UObject& Part)
    {
        bShowsSomething |= !ShowsNothing(Part);
        if (!IsStandIn(Part)) return;

        const FFFXStandInClaims Claims = IFFXStandIn::Execute_GetFFXClaims(const_cast<UObject*>(&Part));
        if (!Summary)
        {
            Summary.Emplace();
            Summary->Claims.Role = Claims.Role;
        }
        bMixesRoles |= Summary->Claims.Role != Claims.Role;

        FFFXStandInClaims& Merged = Summary->Claims;
        Merged.bClaimsAtStart &= Claims.bClaimsAtStart;
        AppendUnique(Merged.Models, Claims.Models);
        AppendUnique(Merged.FieldEffectEntries, Claims.FieldEffectEntries);
        AppendUnique(Merged.SpellMagicIds, Claims.SpellMagicIds);
        AppendUnique(Merged.BattleEffects, Claims.BattleEffects);
    });
    if (bMixesRoles)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [stand-ins] %s both replaces and adds, so it stands in for nothing; split it into one Blueprint of each"),
               *ActorClass.GetPathName());
        return {};
    }
    if (Summary) Summary->bClaimsOnly = !bShowsSomething;
    return Summary;
}

FString FFXStandInSummary::Write() const
{
    const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    const TSharedRef<FJsonObject> ClaimsObject = MakeShared<FJsonObject>();
    FJsonObjectConverter::UStructToJsonObject(FFFXStandInClaims::StaticStruct(), &Claims, ClaimsObject);
    Root->SetObjectField(StandInClaimsField, ClaimsObject);
    Root->SetBoolField(StandInClaimsOnlyField, bClaimsOnly);

    FString Text;
    const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
        TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    FJsonSerializer::Serialize(Root, Writer);
    return Text;
}

TOptional<FFXStandInSummary> FFXStandInSummary::Read(const FAssetData& Asset)
{
    FString Text;
    if (!Asset.GetTagValue(Tag, Text)) return {};

    TSharedPtr<FJsonObject> Root;
    const TSharedPtr<FJsonObject>* ClaimsObject = nullptr;
    FFXStandInSummary Summary;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid()
        || !Root->TryGetObjectField(StandInClaimsField, ClaimsObject)
        || !FJsonObjectConverter::JsonObjectToUStruct((*ClaimsObject).ToSharedRef(), FFFXStandInClaims::StaticStruct(), &Summary.Claims)
        || !Root->TryGetBoolField(StandInClaimsOnlyField, Summary.bClaimsOnly))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [stand-ins] %s's stand-in summary doesn't read; re-save it"), *Asset.PackageName.ToString());
        return {};
    }
    return Summary;
}

#if WITH_EDITOR

namespace
{
    FDelegateHandle StandInSummaryTagsHandle;

    void AddStandInSummaryTag(FAssetRegistryTagsContext Context)
    {
        const UBlueprint* Blueprint = Cast<UBlueprint>(Context.GetObject());
        if (!Blueprint || !Blueprint->GeneratedClass || !Blueprint->GeneratedClass->IsChildOf(AActor::StaticClass())) return;

        const TOptional<FFXStandInSummary> Summary = FFXStandInSummary::Of(*Blueprint->GeneratedClass.Get());
        if (!Summary) return;

        Context.AddTag(UObject::FAssetRegistryTag(FFXStandInSummary::Tag, Summary->Write(), UObject::FAssetRegistryTag::TT_Hidden));
    }
}

void FFXStandInSummary::Register()
{
    StandInSummaryTagsHandle = UObject::FAssetRegistryTag::OnGetExtraObjectTagsWithContext.AddStatic(&AddStandInSummaryTag);
}

void FFXStandInSummary::Unregister()
{
    UObject::FAssetRegistryTag::OnGetExtraObjectTagsWithContext.Remove(StandInSummaryTagsHandle);
}

#endif
