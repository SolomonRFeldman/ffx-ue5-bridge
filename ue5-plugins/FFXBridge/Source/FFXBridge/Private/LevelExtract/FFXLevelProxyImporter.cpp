#include "LevelExtract/FFXLevelProxyImporter.h"

#if WITH_EDITOR

#include "LevelExtract/FFXLevelPayload.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "SceneCapture/StaticMesh/FFXStaticSectionFactory.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"

namespace
{
    const FName ProxyTag(TEXT("FFXProxy"));

    void DestroyPreviousProxies(UWorld* World, const FName LevelTag)
    {
        TArray<AActor*> Stale;
        for (TActorIterator<AActor> It(World); It; ++It)
        {
            if (It->ActorHasTag(ProxyTag) && It->ActorHasTag(LevelTag)) Stale.Add(*It);
        }

        for (AActor* Actor : Stale)
        {
            World->DestroyActor(Actor);
        }
    }

    // Bot: Raw source buffers sit at one tenth of streamed world units - the instance matrix's
    // uniform scale, which the stream has applied and the raw buffers have not.
    constexpr float SourceUnitScale = 10.0f;

    FFXStaticSectionFactory::FSlot ToSlot(const FFXLevelSegment& Segment)
    {
        const FQuat Rotation = FFXWorldTransform::Rotation();
        constexpr float PositionScale = FFXWorldTransform::PositionScale * SourceUnitScale;

        FFXStaticSectionFactory::FSlot Slot;
        Slot.Positions.Reserve(Segment.Positions.Num());
        Slot.Normals.Reserve(Segment.Normals.Num());
        Slot.Uvs.Reserve(Segment.Uvs.Num());
        Slot.Colours.Reserve(Segment.Colours.Num());
        Slot.Indices.Reserve(Segment.Indices.Num());

        for (const FVector3f& P : Segment.Positions)
        {
            Slot.Positions.Add(Rotation.RotateVector(
                FVector(P.X * PositionScale, P.Y * PositionScale, P.Z * PositionScale)));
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
}

int32 FFXLevelProxyImporter::Spawn(UWorld* World, const FFXLevelPayload& Payload)
{
    if (World == nullptr) return 0;

    // Bot: Proxies carry the shared scene key - FFX's level name ("map/bsil/bsil05"), the cluster
    // path's middle segment - not the full virtual path.
    FString LevelName = Payload.ClusterPath;
    int32 SlashIndex;
    if (LevelName.FindLastChar(TEXT('/'), SlashIndex)) LevelName = LevelName.Left(SlashIndex);
    LevelName.RemoveFromEnd(TEXT("/mdl/d3d11"));
    LevelName.RemoveFromStart(TEXT("/ffx_data/gamedata/ps3data/"));

    const FName LevelTag(*LevelName);
    DestroyPreviousProxies(World, LevelTag);

    int32 Spawned = 0;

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

        Actor->Tags = { ProxyTag, LevelTag, FName(*Object.Name) };
        Actor->SetActorLabel(Label);
        Actor->SetFolderPath(FName(*(TEXT("FFXProxies/") + LevelName)));

        ++Spawned;
    }

    return Spawned;
}

#endif
