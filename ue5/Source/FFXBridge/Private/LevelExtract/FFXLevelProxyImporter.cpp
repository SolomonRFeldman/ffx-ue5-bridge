#include "LevelExtract/FFXLevelProxyImporter.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXModelLabel.h"
#include "LevelExtract/FFXFieldEffectProxyTags.h"
#include "LevelExtract/FFXLevelPayload.h"
#include "LevelExtract/FFXLevelProxyTags.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "LevelExtract/FFXStaticSectionFactory.h"
#include "Replacement/FFXFieldEffectDefinition.h"

#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

namespace
{
    void DestroyPreviousProxies(UWorld* World, const FName LevelTag)
    {
        TArray<AActor*> Stale;
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            const bool bProxy = It->ActorHasTag(FFXLevelProxyTags::Marker) || It->ActorHasTag(FFXFieldEffectProxyTags::Marker);
            if (bProxy && It->ActorHasTag(LevelTag)) Stale.Add(*It);
        }

        for (AActor* Actor : Stale)
        {
            World->DestroyActor(Actor);
        }
    }

    // Bot: Raw source buffers sit at one tenth of streamed world units - the instance matrix's
    // uniform scale, which the stream has applied and the raw buffers have not.
    constexpr float SourceUnitScale = 10.0f;

    FVector ToWorldPosition(const FVector3f& SourcePosition)
    {
        constexpr float PositionScale = FFXWorldTransform::PositionScale * SourceUnitScale;
        return FFXWorldTransform::Rotation().RotateVector(FVector(SourcePosition) * PositionScale);
    }

    FFXStaticSectionFactory::FSlot ToSlot(const FFXLevelSegment& Segment)
    {
        const FQuat Rotation = FFXWorldTransform::Rotation();

        FFXStaticSectionFactory::FSlot Slot;
        Slot.Positions.Reserve(Segment.Positions.Num());
        Slot.Normals.Reserve(Segment.Normals.Num());
        Slot.Uvs.Reserve(Segment.Uvs.Num());
        Slot.Colours.Reserve(Segment.Colours.Num());
        Slot.Indices.Reserve(Segment.Indices.Num());

        for (const FVector3f& P : Segment.Positions)
        {
            Slot.Positions.Add(ToWorldPosition(P));
        }

        // Bot: The map's uniform negative scale flips normal directions; the negation restores them.
        for (const FVector3f& N : Segment.Normals)
        {
            Slot.Normals.Add(-Rotation.RotateVector(FVector(N)));
        }

        for (const FVector2f& Uv : Segment.Uvs)
        {
            Slot.Uvs.Add(FVector2D(Uv));
        }

        for (const FLinearColor& Colour : Segment.Colours)
        {
            Slot.Colours.Add(Colour);
        }

        // Bot: Same convention as the mirror: source winding plus the map's mirror is front-facing
        // in UE5, so indices pass through unreversed.
        for (const uint16 Index : Segment.Indices)
        {
            Slot.Indices.Add(Index);
        }

        return Slot;
    }

    UTexture2D* LoadFieldEffectSprite()
    {
        static const TCHAR* SpritePath = TEXT("/Engine/EditorResources/S_Emitter.S_Emitter");

        UTexture2D* Sprite = LoadObject<UTexture2D>(nullptr, SpritePath);
        if (Sprite == nullptr)
        {
            UE_LOG(LogTemp, Error, TEXT("FFXBridge: [proxy import] field effect sprite %s missing; markers use the default sprite."), SpritePath);
        }
        return Sprite;
    }

    // Bot: A field effect proxy is a screen-sized billboard at the entry's position: FFX's own transform
    // sizes the effect's particles, not the marker. Rotation and scale are left unused. An entry the map file
    // leaves at the origin has no authored spot (FFX places it at run time), so it goes in a folder of its own.
    bool SpawnFieldEffectProxy(UWorld* World, const FString& LevelName, const FFXLevelFieldEffectEntry& Entry, UTexture2D* Sprite)
    {
        FActorSpawnParameters Params;
        Params.ObjectFlags = RF_Transient;

        AActor* Actor = World->SpawnActor<AActor>(Params);
        if (Actor == nullptr) return false;

        UBillboardComponent* Marker = NewObject<UBillboardComponent>(Actor, TEXT("FieldEffectMarker"), RF_Transient);
        if (Sprite != nullptr) Marker->SetSprite(Sprite);
        Marker->bIsScreenSizeScaled = true;
        Actor->SetRootComponent(Marker);
        Actor->AddInstanceComponent(Marker);
        Marker->RegisterComponent();

        Actor->SetActorLocation(ToWorldPosition(Entry.Position));

        FFXFieldEffectProxyTags::FIdentity Identity;
        Identity.LevelName  = LevelName;
        Identity.EntryIndex = FString::FromInt(Entry.EntryIndex);
        Identity.Definition = FFXFieldEffectDefinition::ToText(Entry.Definition);
        Identity.Kind       = Entry.Kind;

        Actor->Tags = FFXFieldEffectProxyTags::Make(Identity);
        const FString What = Entry.Models.IsEmpty() ? Entry.Kind : FString::Printf(TEXT("%s · %s"), *FFXModelLabel::Of(Entry.Models[0]), *Entry.Kind);
        Actor->SetActorLabel(FString::Printf(TEXT("fx %d %s (%d rooms)"), Entry.EntryIndex, *What, Entry.Reach));
        const TCHAR* Folder = Entry.Position.IsZero() ? TEXT("/FieldEffects/AtOrigin") : TEXT("/FieldEffects");
        Actor->SetFolderPath(FName(*(TEXT("FFXProxies/") + LevelName + Folder)));
        return true;
    }
}

FFXLevelProxyImporter::FSpawnCounts FFXLevelProxyImporter::Spawn(UWorld* World, const FFXLevelPayload& Payload)
{
    FSpawnCounts Spawned;
    if (World == nullptr) return Spawned;

    // Bot: Proxies carry the shared scene key - FFX's level name ("map/bsil/bsil05"), the cluster
    // path's middle segment - not the full virtual path.
    FString LevelName = Payload.ClusterPath;
    int32 SlashIndex;
    if (LevelName.FindLastChar(TEXT('/'), SlashIndex)) LevelName = LevelName.Left(SlashIndex);
    LevelName.RemoveFromEnd(TEXT("/mdl/d3d11"));
    LevelName.RemoveFromStart(TEXT("/ffx_data/gamedata/ps3data/"));

    const FName LevelTag(*LevelName);
    DestroyPreviousProxies(World, LevelTag);

    for (int32 o = 0; o < Payload.Objects.Num(); ++o)
    {
        const FFXLevelObject& Object = Payload.Objects[o];
        const FString Label = Object.Name.IsEmpty()
            ? FString::Printf(TEXT("Unnamed_%d"), o)
            : Object.Name;

        FActorSpawnParameters Params;
        Params.ObjectFlags = RF_Transient;

        AActor* Actor = World->SpawnActor<AActor>(Params);
        if (Actor == nullptr) continue;

        USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("ProxyRoot"), RF_Transient);
        Actor->SetRootComponent(Root);
        Actor->AddInstanceComponent(Root);
        Root->RegisterComponent();

        TArray<FFXStaticSectionFactory::FSlot> Slots;
        Slots.Reserve(Object.Segments.Num());
        for (const FFXLevelSegment& Segment : Object.Segments)
        {
            Slots.Add(ToSlot(Segment));
        }

        if (FFXStaticSectionFactory::Create(Root, Slots, FName(*Label)) == nullptr)
        {
            World->DestroyActor(Actor);
            continue;
        }

        Actor->Tags = { FFXLevelProxyTags::Marker, LevelTag, FName(*Object.Name) };
        Actor->SetActorLabel(Label);
        Actor->SetFolderPath(FName(*(TEXT("FFXProxies/") + LevelName)));

        ++Spawned.Shapes;
    }

    UTexture2D* FieldEffectSprite = Payload.FieldEffectEntries.IsEmpty() ? nullptr : LoadFieldEffectSprite();
    for (const FFXLevelFieldEffectEntry& Entry : Payload.FieldEffectEntries)
    {
        if (SpawnFieldEffectProxy(World, LevelName, Entry, FieldEffectSprite)) ++Spawned.FieldEffects;
    }

    return Spawned;
}

#endif
