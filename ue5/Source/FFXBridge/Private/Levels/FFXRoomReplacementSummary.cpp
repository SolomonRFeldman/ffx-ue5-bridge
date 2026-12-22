#include "Levels/FFXRoomReplacementSummary.h"

#include "AssetRegistry/AssetData.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXRoomReplacementComponent.h"
#include "Realization/FFXRealizedActors.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/AssetRegistryTagsContext.h"
#include "UObject/UObjectHash.h"

const FName FFXRoomReplacementSummary::Tag(TEXT("FFXRoomReplacements"));

namespace
{
    const TCHAR* ActorField      = TEXT("actor");
    const TCHAR* PartsField      = TEXT("parts");
    const TCHAR* LevelField      = TEXT("level");
    const TCHAR* ShapesField     = TEXT("shapes");
    const TCHAR* ReplacesField   = TEXT("replaces");
    const TCHAR* KeepField       = TEXT("keepFFX");
    const TCHAR* LeftToFFXField  = TEXT("leftToFFX");
    const TCHAR* RoomClaimsOnlyField = TEXT("claimsOnly");

    // Bot: Only a bare root and FFX Replacements; editor-only sprites don't count.
    bool HasNothingToShow(const AActor& Actor)
    {
        bool bShows = false;
        ForEachObjectWithOuter(&Actor, [&bShows](UObject* Object)
        {
            const UActorComponent* Component = Cast<UActorComponent>(Object);
            if (!IsValid(Component) || Component->IsTemplate() || Component->IsEditorOnly()) return;
            if (Component->IsA<UFFXRoomReplacementComponent>() || Component->GetClass() == USceneComponent::StaticClass()) return;
            bShows = true;
        }, EGetObjectsFlags::None);
        return !bShows;
    }

    TArray<TSharedPtr<FJsonValue>> ToJson(const TArray<FString>& Strings)
    {
        TArray<TSharedPtr<FJsonValue>> Values;
        for (const FString& String : Strings) Values.Add(MakeShared<FJsonValueString>(String));
        return Values;
    }

    TArray<FString> FromJson(const FJsonObject& Entry, const TCHAR* Field)
    {
        TArray<FString> Strings;
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Entry.TryGetArrayField(Field, Values)) return Strings;
        for (const TSharedPtr<FJsonValue>& Value : *Values) Strings.Add(Value->AsString());
        return Strings;
    }
}

TArray<FFXRoomActorClaims> FFXRoomReplacementSummary::Of(const ULevel& Level)
{
    TArray<FFXRoomActorClaims> Claims;
    for (const AActor* Actor : Level.Actors)
    {
        if (!IsValid(Actor)) continue;

        const TArray<UFFXRoomReplacementComponent*> Components = UFFXRoomReplacementComponent::On(*Actor);
        if (Components.IsEmpty()) continue;

        FFXRoomActorClaims& Claim = Claims.AddDefaulted_GetRef();
        Claim.Actor = Actor->GetFName();
        Claim.bClaimsOnly = HasNothingToShow(*Actor);
        for (const UFFXRoomReplacementComponent* Component : Components)
        {
            for (const EFFXRoomPart Part : Component->RoomParts) Claim.RoomParts.AddUnique(PartName(Part));
            if (!Component->LevelName.IsEmpty()) Claim.LevelName = Component->LevelName;
            for (const FString& Shape : Component->ShapeNames) Claim.ShapeNames.AddUnique(Shape);
            for (const TSoftObjectPtr<AActor>& Replaced : Component->ReplacedActors)
            {
                // Bot: Play-in-editor rewrites soft paths to its UEDPIE_ copies of the packages.
                if (!Replaced.IsNull()) Claim.ReplacedActors.AddUnique(UWorld::RemovePIEPrefix(Replaced.ToSoftObjectPath().ToString()));
            }
            Claim.bKeepFFXDrawing |= Component->bKeepFFXDrawing;
        }
        if (const AFFXRealizedActors* RealizedActors = Cast<AFFXRealizedActors>(Actor)) Claim.ModelsLeftToFFX = RealizedActors->LeaveToFFX;
        Claim.RoomParts.Sort();
        Claim.ShapeNames.Sort();
        Claim.ReplacedActors.Sort();
    }
    Claims.Sort([](const FFXRoomActorClaims& A, const FFXRoomActorClaims& B) { return A.Actor.LexicalLess(B.Actor); });
    return Claims;
}

FString FFXRoomReplacementSummary::PartName(EFFXRoomPart Part)
{
    return StaticEnum<EFFXRoomPart>()->GetNameStringByValue(static_cast<int64>(Part));
}

FString FFXRoomReplacementSummary::Write(const TArray<FFXRoomActorClaims>& Claims)
{
    TArray<TSharedPtr<FJsonValue>> Entries;
    for (const FFXRoomActorClaims& Claim : Claims)
    {
        const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
        Entry->SetStringField(ActorField, Claim.Actor.ToString());
        Entry->SetArrayField(PartsField, ToJson(Claim.RoomParts));
        Entry->SetStringField(LevelField, Claim.LevelName);
        Entry->SetArrayField(ShapesField, ToJson(Claim.ShapeNames));
        Entry->SetArrayField(ReplacesField, ToJson(Claim.ReplacedActors));
        Entry->SetArrayField(LeftToFFXField, ToJson(Claim.ModelsLeftToFFX));
        Entry->SetBoolField(KeepField, Claim.bKeepFFXDrawing);
        Entry->SetBoolField(RoomClaimsOnlyField, Claim.bClaimsOnly);
        Entries.Add(MakeShared<FJsonValueObject>(Entry));
    }

    FString Text;
    const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
        TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    FJsonSerializer::Serialize(Entries, Writer);
    return Text;
}

TOptional<TArray<FFXRoomActorClaims>> FFXRoomReplacementSummary::Read(const FAssetData& Asset)
{
    FString Text;
    if (!Asset.GetTagValue(Tag, Text)) return {};

    TArray<TSharedPtr<FJsonValue>> Entries;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Entries))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [room-roles] %s's replacement summary doesn't parse; re-save the level"),
               *Asset.PackageName.ToString());
        return {};
    }

    TArray<FFXRoomActorClaims> Claims;
    for (const TSharedPtr<FJsonValue>& Value : Entries)
    {
        const TSharedPtr<FJsonObject> Entry = Value->AsObject();
        FString Actor;
        if (!Entry.IsValid() || !Entry->TryGetStringField(ActorField, Actor))
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: [room-roles] %s was saved with an older replacement summary; re-save the level"),
                   *Asset.PackageName.ToString());
            return {};
        }

        FFXRoomActorClaims& Claim = Claims.AddDefaulted_GetRef();
        Claim.Actor = FName(Actor);
        Claim.RoomParts = FromJson(*Entry, PartsField);
        Claim.LevelName = Entry->GetStringField(LevelField);
        Claim.ShapeNames = FromJson(*Entry, ShapesField);
        Claim.ReplacedActors = FromJson(*Entry, ReplacesField);
        Claim.ModelsLeftToFFX = FromJson(*Entry, LeftToFFXField);
        Claim.bKeepFFXDrawing = Entry->GetBoolField(KeepField);
        Claim.bClaimsOnly = Entry->GetBoolField(RoomClaimsOnlyField);
    }
    return Claims;
}

#if WITH_EDITOR

namespace
{
    FDelegateHandle RoomSummaryTagsHandle;

    void AddRoomSummaryTag(FAssetRegistryTagsContext Context)
    {
        const UWorld* World = Cast<UWorld>(Context.GetObject());
        if (!World || !World->PersistentLevel || !FFXRoomLevelDiscovery::IsRoomLevel(World->GetPackage()->GetName())) return;

        const TArray<FFXRoomActorClaims> Claims = FFXRoomReplacementSummary::Of(*World->PersistentLevel);
        if (World->IsPartitionedWorld() && !Claims.IsEmpty())
        {
            UE_LOG(LogTemp, Error,
                   TEXT("FFXBridge: [room-roles] %s is a World Partition level, whose claims can't be read before it streams; move them to a plain room level"),
                   *World->GetPackage()->GetName());
            return;
        }

        Context.AddTag(UObject::FAssetRegistryTag(FFXRoomReplacementSummary::Tag, FFXRoomReplacementSummary::Write(Claims),
                                                  UObject::FAssetRegistryTag::TT_Hidden));
    }
}

void FFXRoomReplacementSummary::Register()
{
    RoomSummaryTagsHandle = UObject::FAssetRegistryTag::OnGetExtraObjectTagsWithContext.AddStatic(&AddRoomSummaryTag);
}

void FFXRoomReplacementSummary::Unregister()
{
    UObject::FAssetRegistryTag::OnGetExtraObjectTagsWithContext.Remove(RoomSummaryTagsHandle);
}

#endif
