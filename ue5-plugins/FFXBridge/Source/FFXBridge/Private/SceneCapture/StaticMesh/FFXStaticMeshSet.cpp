#include "SceneCapture/StaticMesh/FFXStaticMeshSet.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneCapture/FFXSceneGroupTable.h"
#include "SceneCapture/FFXSceneMaterialBinder.h"
#include "SceneCapture/StaticMesh/FFXStaticSectionFactory.h"

void FFXStaticMeshSet::OnSceneGeneration(int32 InGeneration)
{
    if (InGeneration == Generation)
    {
        return;
    }

    Flush();
    Generation = InGeneration;
}

void FFXStaticMeshSet::Accumulate(const FFXSceneGeometryStream::FDrawRange& Draw, int64 GroupKey)
{
    GroupKeys.Add(GroupKey);

    TArray<FFXSceneGeometryAssembler::FDrawSpan>& Accumulated =
        DrawsByMeshId.FindOrAdd(Draw.MeshId).FindOrAdd(GroupKey);

    const FFXSceneGeometryAssembler::FDrawSpan Entry{ Draw.FirstVertex, Draw.VertexCount, Draw.bHasVertexColor };
    if (!Accumulated.Contains(Entry))
    {
        Accumulated.Add(Entry);
        PendingBuilds.Add(Draw.MeshId);
    }
}

void FFXStaticMeshSet::BuildPending(
    const FFXSceneGeometryStream::FFrame& Frame,
    FFXSceneGeometryAssembler& Assembler,
    const FFXSceneGroupTable& Groups,
    UFFXSceneMaterialBinder* Binder,
    const FVector& Eye,
    USceneComponent* Parent)
{
    for (int32 MeshId : PendingBuilds)
    {
        const double BuildStart = FPlatformTime::Seconds();
        BuildOne(Frame, Assembler, Groups, Binder, Eye, Parent, MeshId);
        const double BuildMs = (FPlatformTime::Seconds() - BuildStart) * 1000.0;

        // Bot: A slow rebuild stalls the game thread and reads as a frozen camera; keep it loud.
        if (BuildMs > 20.0)
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [static-mesh] PMesh %d rebuild took %.0fms"),
                MeshId, BuildMs);
        }
    }
    PendingBuilds.Reset();
}

void FFXStaticMeshSet::BuildOne(
    const FFXSceneGeometryStream::FFrame& Frame,
    FFXSceneGeometryAssembler& Assembler,
    const FFXSceneGroupTable& Groups,
    UFFXSceneMaterialBinder* Binder,
    const FVector& Eye,
    USceneComponent* Parent,
    int32 MeshId)
{
    const TMap<int64, TArray<FFXSceneGeometryAssembler::FDrawSpan>>* DrawsByGroup = DrawsByMeshId.Find(MeshId);
    if (!DrawsByGroup) return;

    TArray<FFXStaticSectionFactory::FSlot> Slots;
    Slots.Reserve(DrawsByGroup->Num());

    FFXSceneGeometryAssembler::FWeldTopology StaticWeld;

    for (const TPair<int64, TArray<FFXSceneGeometryAssembler::FDrawSpan>>& Group : *DrawsByGroup)
    {
        StaticWeld = FFXSceneGeometryAssembler::FWeldTopology();
        if (Assembler.Fill(Frame, Group.Value, Groups.IsTranslucent(Group.Key), Eye, StaticWeld) == 0)
        {
            continue;
        }

        FFXStaticSectionFactory::FSlot& Slot = Slots.AddDefaulted_GetRef();
        Slot.Positions = Assembler.Positions();
        Slot.Normals   = Assembler.Normals();
        Slot.Uvs       = Assembler.Uvs();
        Slot.Colours   = Assembler.Colors();
        Slot.Indices   = Assembler.Indices();
        Slot.Material  = Binder ? Binder->Bind(Group.Key, Groups) : nullptr;
    }

    if (Slots.Num() == 0) return;

    UStaticMeshComponent* Built = FFXStaticSectionFactory::Create(
        Parent, Slots,
        FName(*FString::Printf(TEXT("FFXStaticMesh_%d_%d"), MeshId, ++BuildSerial)));

    if (!Built) return;

    // Bot: The previous build is a subset of this one, so it goes only once its replacement exists.
    TWeakObjectPtr<UStaticMeshComponent> Previous;
    if (MeshByMeshId.RemoveAndCopyValue(MeshId, Previous) && Previous.IsValid())
    {
        Previous->DestroyComponent();
    }

    MeshByMeshId.Add(MeshId, Built);
}

void FFXStaticMeshSet::Flush()
{
    for (const TPair<int32, TWeakObjectPtr<UStaticMeshComponent>>& Entry : MeshByMeshId)
    {
        if (UStaticMeshComponent* Component = Entry.Value.Get())
        {
            Component->DestroyComponent();
        }
    }

    MeshByMeshId.Reset();
    DrawsByMeshId.Reset();
    PendingBuilds.Reset();
    GroupKeys.Reset();
}
