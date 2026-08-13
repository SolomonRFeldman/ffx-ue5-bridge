#include "SceneCapture/FFXSceneGeometryComponent.h"

#include "Effects/FFXEffectDrawCollector.h"
#include "Effects/FFXEffectRenderer.h"
#include "SceneViewExtension.h"
#include "SceneCapture/FFXSceneGroupKey.h"
#include "SceneCapture/FFXSceneMaterialBinder.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "Algo/Sort.h"
#include "Hash/xxhash.h"
#include "Materials/MaterialInstanceDynamic.h"

UFFXSceneGeometryComponent::UFFXSceneGeometryComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;

    SetCastShadow(true);

    MaterialBinder = CreateDefaultSubobject<UFFXSceneMaterialBinder>(TEXT("MaterialBinder"));
}

void UFFXSceneGeometryComponent::BeginPlay()
{
    Super::BeginPlay();
    Stream = MakeUnique<FFXSceneGeometryStream>();

    // Bot: FSceneViewExtensions registers itself with the engine on construction and draws for every
    // view; the component only feeds it.
    if (!EffectRenderer.IsValid())
    {
        EffectRenderer = FSceneViewExtensions::NewExtension<FFXEffectRenderer>();
    }

    if (AActor* Owner = GetOwner())
    {
        VolatileMesh = NewObject<UProceduralMeshComponent>(Owner, TEXT("FFXVolatileSections"));
        VolatileMesh->SetupAttachment(this);
        VolatileMesh->RegisterComponent();
        VolatileMesh->SetCastShadow(CastShadow);
    }

    if (MaterialBinder)
    {
        MaterialBinder->LoadDefaultMaterials();
    }
}

void UFFXSceneGeometryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Stream.Reset();
    Super::EndPlay(EndPlayReason);
}

void UFFXSceneGeometryComponent::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!Stream.IsValid())
    {
        return;
    }

    FFXSceneGeometryStream::FFrame Frame;
    if (!Stream->Poll(Frame))
    {
        if (++TicksSinceTextureRetry >= 15)
        {
            TicksSinceTextureRetry = 0;
            RetryPendingTextures();
        }
        return;
    }

    if (Frame.bHasCamera)
    {
        StreamCamera.Read(Frame.CameraBlock);
    }

    RebuildFromFrame(Frame);
}

void UFFXSceneGeometryComponent::RebuildFromFrame(const FFXSceneGeometryStream::FFrame& Frame)
{
    if (Frame.Positions.Num() < 3)
    {
        return;
    }

    if (EffectRenderer.IsValid())
    {
        EffectRenderer->SetFrameData(
            FFXEffectDrawCollector::Collect(Frame, StreamCamera, MaterialBinder));
    }

    TMap<int32, TArray<int32>> DrawsByGroup;
    for (int32 i = 0; i < Frame.Draws.Num(); ++i)
    {
        const FFXSceneGeometryStream::FDrawRange& Draw = Frame.Draws[i];

        // Bot: The effect collector already took these. Sectioning them as well composites them twice.
        if (Draw.Effect.IsEffect())
        {
            continue;
        }

        const int32 GroupKey = FFXSceneGroupKey::Make(Draw);
        DrawsByGroup.FindOrAdd(GroupKey).Add(i);
        Groups.Record(GroupKey, Draw);
    }

    ++RebuildCounter;

    // Bot: Guards a frame that carried nothing, not one whose draws all went to the custom pass - that
    // one still has to release the sections those draws used to own.
    if (Frame.Draws.Num() == 0)
    {
        return;
    }

    TArray<int32> RemovedGroups;
    for (const TPair<int32, FSectionState>& State : SectionsByGroupKey)
    {
        if (!DrawsByGroup.Contains(State.Key))
        {
            RemovedGroups.Add(State.Key);
        }
    }
    for (int32 GroupKey : RemovedGroups)
    {
        FSectionState Removed;
        SectionsByGroupKey.RemoveAndCopyValue(GroupKey, Removed);
        ReleaseSection(GroupKey, Removed);
        ++ChurnByGroupKey.FindOrAdd(GroupKey);
        if (MaterialBinder) MaterialBinder->CancelTextureRetry(GroupKey);
        WeldByGroupKey.Remove(GroupKey);
    }

    for (const TPair<int32, TArray<int32>>& Group : DrawsByGroup)
    {
        FXxHash64Builder GroupHashBuilder;
        int32 PredictedVertices = 0;
        for (int32 DrawIndex : Group.Value)
        {
            GroupHashBuilder.Update(&Frame.Draws[DrawIndex].ContentHash, sizeof(uint64));
            PredictedVertices += (static_cast<int32>(Frame.Draws[DrawIndex].VertexCount) / 3) * 3;
        }
        const uint64 GroupHash = GroupHashBuilder.Finalize().Hash;

        LastUsedRebuildByGroupKey.Add(Group.Key, RebuildCounter);

        FSectionState* State = SectionsByGroupKey.Find(Group.Key);
        if (State && State->GroupHash == GroupHash)
        {
            continue;
        }

        if (State && State->EmittedVertices != PredictedVertices)
        {
            ++ChurnByGroupKey.FindOrAdd(Group.Key);
        }
        const bool bDedicated = Groups.IsTranslucent(Group.Key);
        const bool bVolatile  = !bDedicated
                             && ChurnByGroupKey.FindRef(Group.Key) >= 2 && VolatileMesh.IsValid();

        if (State && (State->bVolatile != bVolatile || State->bDedicated != bDedicated))
        {
            ReleaseSection(Group.Key, *State);
            SectionsByGroupKey.Remove(Group.Key);
            State = nullptr;
        }

        UProceduralMeshComponent* Mesh =
            bDedicated ? FindOrCreateDedicatedMesh(Group.Key) : &MeshForTier(bVolatile);
        if (!Mesh)
        {
            continue;
        }

        const bool bReusingSection = State != nullptr;
        const int32 SectionIndex = bDedicated
            ? 0
            : (bReusingSection ? State->SectionIndex : AllocateSectionIndex(bVolatile));
        const int32 Emitted = BuildSection(Frame, *Mesh, SectionIndex, Group.Key, Group.Value);

        if (Emitted == 0 && !bReusingSection)
        {
            if (bDedicated) DestroyDedicatedMesh(Group.Key);
            else (bVolatile ? VolatileFreeSectionIndices : FreeSectionIndices).Add(SectionIndex);
            continue;
        }

        FSectionState& NewState = SectionsByGroupKey.FindOrAdd(Group.Key);
        NewState.SectionIndex    = SectionIndex;
        NewState.GroupHash       = GroupHash;
        NewState.EmittedVertices = Emitted;
        NewState.bVolatile       = bVolatile;
        NewState.bDedicated      = bDedicated;
    }

    PruneStaleCaches();
}

UProceduralMeshComponent& UFFXSceneGeometryComponent::MeshForTier(bool bVolatile)
{
    return bVolatile ? *VolatileMesh.Get() : *this;
}

UProceduralMeshComponent& UFFXSceneGeometryComponent::MeshForSection(
    int32 GroupKey, const FSectionState& State)
{
    TWeakObjectPtr<UProceduralMeshComponent>* Mesh =
        State.bDedicated ? DedicatedMeshByGroupKey.Find(GroupKey) : nullptr;

    return Mesh && Mesh->IsValid() ? *Mesh->Get() : MeshForTier(State.bVolatile);
}

UProceduralMeshComponent* UFFXSceneGeometryComponent::FindOrCreateDedicatedMesh(int32 GroupKey)
{
    // The entry can outlive its component if the owner tears it down.
    if (TWeakObjectPtr<UProceduralMeshComponent>* Existing = DedicatedMeshByGroupKey.Find(GroupKey))
    {
        if (Existing->IsValid()) return Existing->Get();
        DedicatedMeshByGroupKey.Remove(GroupKey);
    }

    AActor* Owner = GetOwner();
    if (!Owner) return nullptr;

    UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(
        Owner, *FString::Printf(TEXT("FFXTranslucent_%d"), GroupKey));

    Mesh->SetupAttachment(this);
    Mesh->RegisterComponent();
    Mesh->SetCastShadow(CastShadow);

    DedicatedMeshByGroupKey.Add(GroupKey, Mesh);
    return Mesh;
}

void UFFXSceneGeometryComponent::DestroyDedicatedMesh(int32 GroupKey)
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    if (DedicatedMeshByGroupKey.RemoveAndCopyValue(GroupKey, Mesh) && Mesh.IsValid())
    {
        Mesh->DestroyComponent();
    }
}

int32 UFFXSceneGeometryComponent::AllocateSectionIndex(bool bVolatile)
{
    if (bVolatile)
    {
        return VolatileFreeSectionIndices.Num() > 0 ? VolatileFreeSectionIndices.Pop() : VolatileNextSectionIndex++;
    }
    return FreeSectionIndices.Num() > 0 ? FreeSectionIndices.Pop() : NextSectionIndex++;
}

void UFFXSceneGeometryComponent::ReleaseSection(int32 GroupKey, const FSectionState& State)
{
    if (State.bDedicated)
    {
        DestroyDedicatedMesh(GroupKey);
        return;
    }

    MeshForTier(State.bVolatile).ClearMeshSection(State.SectionIndex);
    (State.bVolatile ? VolatileFreeSectionIndices : FreeSectionIndices).Add(State.SectionIndex);
}

void UFFXSceneGeometryComponent::RetryPendingTextures()
{
    if (!MaterialBinder)
    {
        return;
    }

    // Copied: binding mutates the pending set.
    TArray<int32> Pending = MaterialBinder->GroupsAwaitingTexture().Array();
    for (int32 GroupKey : Pending)
    {
        const FSectionState* State = SectionsByGroupKey.Find(GroupKey);
        if (!State)
        {
            MaterialBinder->CancelTextureRetry(GroupKey);
            continue;
        }

        ApplySectionMaterial(MeshForSection(GroupKey, *State), State->SectionIndex, GroupKey);
    }
}

void UFFXSceneGeometryComponent::PruneStaleCaches()
{
    constexpr uint64 kStaleAfterRebuilds = 20;

    TArray<int32> StaleGroupKeys;
    for (const TPair<int32, uint64>& LastUsed : LastUsedRebuildByGroupKey)
    {
        if (RebuildCounter - LastUsed.Value > kStaleAfterRebuilds)
        {
            StaleGroupKeys.Add(LastUsed.Key);
        }
    }
    if (StaleGroupKeys.Num() == 0)
    {
        return;
    }

    for (int32 GroupKey : StaleGroupKeys)
    {
        LastUsedRebuildByGroupKey.Remove(GroupKey);
        Groups.Forget(GroupKey);
        if (MaterialBinder) MaterialBinder->Forget(GroupKey);
    }

    if (MaterialBinder)
    {
        MaterialBinder->PruneUnreferencedTextures();
    }
}

int32 UFFXSceneGeometryComponent::BuildSection(
    const FFXSceneGeometryStream::FFrame& Frame,
    UProceduralMeshComponent& TargetMesh,
    int32 SectionIndex,
    int32 GroupKey,
    TArrayView<const int32> DrawIndices)
{
    ScratchPositions.Reset();
    ScratchIndices.Reset();
    ScratchUVs.Reset();
    ScratchNormals.Reset();
    ScratchColors.Reset();
    ScratchTangents.Reset();

    const FQuat Rotation = FFXWorldTransform::Rotation();
    constexpr float PositionScale = FFXWorldTransform::PositionScale;

    const FLinearColor NeutralColor(0.5f, 0.5f, 0.5f, 1.0f);

    const auto AppendRange = [&](int32 FirstVertex, int32 RangeCount, bool bHasVertexColor)
    {
        const int32 Usable = (RangeCount / 3) * 3;
        for (int32 v = 0; v < Usable; ++v)
        {
            const int32 i = FirstVertex + v;

            const FVector3f& P = Frame.Positions[i];
            const FVector Position = Rotation.RotateVector(
                FVector(P.X * PositionScale, P.Y * PositionScale, P.Z * PositionScale));
            ScratchPositions.Emplace(Position);

            const FVector2f& UV = Frame.UVs[i];
            ScratchUVs.Emplace(UV.X, UV.Y);

            if (bHasVertexColor)
            {
                const FVector3f& C = Frame.Colors[i];
                ScratchColors.Emplace(C.X, C.Y, C.Z, 1.0f);
            }
            else
            {
                ScratchColors.Add(NeutralColor);
            }
        }
    };

    for (int32 DrawIndex : DrawIndices)
    {
        const FFXSceneGeometryStream::FDrawRange& Draw = Frame.Draws[DrawIndex];
        AppendRange(static_cast<int32>(Draw.FirstVertex), static_cast<int32>(Draw.VertexCount),
                    Draw.bHasVertexColor);
    }

    const int32 EmittedVertices = ScratchPositions.Num();
    if (EmittedVertices < 3)
    {
        return 0;
    }

    // Captured winding reads back-facing in UE5, and FFXWorldTransform's mirror reverses facing
    // once more - the two cancel. If the map's sign ever changes, reverse the winding here.
    const int32 TriangleCount = EmittedVertices / 3;

    // Nothing sorts triangles within a section, so a self-overlapping translucent surface would
    // draw in buffer order.
    if (Groups.IsTranslucent(GroupKey) && TriangleCount > 1)
    {
        const FVector Eye = FFXWorldTransform::Rotation().RotateVector(
            StreamCamera.GetEyePosition() * FFXWorldTransform::PositionScale);

        ScratchTriangleOrder.Reset(TriangleCount);
        ScratchTriangleDepth.Reset(TriangleCount);

        for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
        {
            const int32 Base = Triangle * 3;
            const FVector Centroid =
                (ScratchPositions[Base] + ScratchPositions[Base + 1] + ScratchPositions[Base + 2]) / 3.0;

            ScratchTriangleDepth.Add(FVector::DistSquared(Centroid, Eye));
            ScratchTriangleOrder.Add(Triangle);
        }

        Algo::Sort(ScratchTriangleOrder, [this](int32 A, int32 B)
        {
            return ScratchTriangleDepth[A] > ScratchTriangleDepth[B];
        });

        for (int32 Triangle : ScratchTriangleOrder)
        {
            const int32 Base = Triangle * 3;
            ScratchIndices.Add(Base + 0);
            ScratchIndices.Add(Base + 1);
            ScratchIndices.Add(Base + 2);
        }
    }
    else
    {
        for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
        {
            const int32 Base = Triangle * 3;
            ScratchIndices.Add(Base + 0);
            ScratchIndices.Add(Base + 1);
            ScratchIndices.Add(Base + 2);
        }
    }

    GenerateNormals(GroupKey);

    // CreateMeshSection recreates the whole scene proxy; UpdateMeshSection patches just this one.
    const FProcMeshSection* Existing = TargetMesh.GetProcMeshSection(SectionIndex);
    if (Existing && Existing->ProcVertexBuffer.Num() == EmittedVertices)
    {
        TargetMesh.UpdateMeshSection_LinearColor(
            SectionIndex,
            ScratchPositions,
            ScratchNormals,
            ScratchUVs,
            ScratchColors,
            ScratchTangents,
            /*bSRGBConversion*/ false);
    }
    else
    {
        TargetMesh.CreateMeshSection_LinearColor(
            SectionIndex,
            ScratchPositions,
            ScratchIndices,
            ScratchNormals,
            ScratchUVs,
            ScratchColors,
            ScratchTangents,
            false);
    }

    ApplySectionMaterial(TargetMesh, SectionIndex, GroupKey);
    return EmittedVertices;
}

void UFFXSceneGeometryComponent::GenerateNormals(int32 GroupKey)
{
    const int32 VertexCount = ScratchPositions.Num();
    const int32 TriangleCount = ScratchIndices.Num() / 3;
    if (VertexCount < 3 || TriangleCount == 0)
    {
        return;
    }

    constexpr uint64 kWeldRefreshRebuilds = 300;

    FWeldTopology& Weld = WeldByGroupKey.FindOrAdd(GroupKey);
    if (Weld.GroupIndexByVertex.Num() != VertexCount ||
        RebuildCounter - Weld.BuiltAtRebuild > kWeldRefreshRebuilds)
    {
        TMap<FVector, int32> GroupByPosition;
        GroupByPosition.Reserve(VertexCount);

        Weld.GroupIndexByVertex.SetNumUninitialized(VertexCount);
        Weld.GroupCount = 0;

        for (int32 Index = 0; Index < VertexCount; ++Index)
        {
            int32* Existing = GroupByPosition.Find(ScratchPositions[Index]);
            if (!Existing)
            {
                Existing = &GroupByPosition.Add(ScratchPositions[Index], Weld.GroupCount++);
            }
            Weld.GroupIndexByVertex[Index] = *Existing;
        }

        Weld.BuiltAtRebuild = RebuildCounter;
    }

    ScratchNormals.SetNumZeroed(VertexCount);
    ScratchFaceNormals.SetNumUninitialized(TriangleCount);
    ScratchWeldAccumulators.Reset();
    ScratchWeldAccumulators.SetNumZeroed(Weld.GroupCount);

    for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
    {
        const int32 I0 = ScratchIndices[Triangle * 3 + 0];
        const int32 I1 = ScratchIndices[Triangle * 3 + 1];
        const int32 I2 = ScratchIndices[Triangle * 3 + 2];

        const FVector Weighted = FVector::CrossProduct(
            ScratchPositions[I2] - ScratchPositions[I0],
            ScratchPositions[I1] - ScratchPositions[I0]);
        ScratchFaceNormals[Triangle] = Weighted;

        ScratchWeldAccumulators[Weld.GroupIndexByVertex[I0]] += Weighted;
        ScratchWeldAccumulators[Weld.GroupIndexByVertex[I1]] += Weighted;
        ScratchWeldAccumulators[Weld.GroupIndexByVertex[I2]] += Weighted;
    }

    const double CreaseThreshold = FMath::Cos(FMath::DegreesToRadians(SmoothingAngle));

    for (int32 Triangle = 0; Triangle < TriangleCount; ++Triangle)
    {
        const FVector FaceNormal = ScratchFaceNormals[Triangle].GetSafeNormal();

        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const int32 Index = ScratchIndices[Triangle * 3 + Corner];

            FVector Smoothed = ScratchWeldAccumulators[Weld.GroupIndexByVertex[Index]].GetSafeNormal();
            if (Smoothed.IsNearlyZero() || FVector::DotProduct(Smoothed, FaceNormal) < CreaseThreshold)
            {
                Smoothed = FaceNormal;
            }

            ScratchNormals[Index] = Smoothed;
        }
    }
}

void UFFXSceneGeometryComponent::ApplySectionMaterial(
    UProceduralMeshComponent& TargetMesh, int32 SectionIndex, int32 GroupKey)
{
    if (!bApplyMaterials)
    {
        TargetMesh.SetMaterial(SectionIndex, nullptr);
        return;
    }

    if (!MaterialBinder)
    {
        return;
    }

    if (UMaterialInstanceDynamic* Instance = MaterialBinder->Bind(GroupKey, Groups))
    {
        TargetMesh.SetMaterial(SectionIndex, Instance);
    }
}
