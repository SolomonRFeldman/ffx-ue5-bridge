#include "SceneCapture/FFXSceneGeometryComponent.h"

#include "Effects/FFXEffectDrawCollector.h"
#include "Effects/FFXEffectRenderer.h"
#include "SceneViewExtension.h"
#include "SceneCapture/FFXSceneGroupKey.h"
#include "SceneCapture/FFXSceneMaterialBinder.h"
#include "SceneCapture/FFXWorldTransform.h"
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
    if (Frame.Positions.Num() < 3 && Frame.StaticVertexCount() < 3)
    {
        return;
    }

    if (EffectRenderer.IsValid())
    {
        EffectRenderer->SetFrameData(
            FFXEffectDrawCollector::Collect(Frame, StreamCamera, MaterialBinder));
    }

    StaticMeshes.OnSceneGeneration(Frame.SceneGeneration);

    Assembler.SetSmoothingAngle(SmoothingAngle);
    Assembler.BeginRebuild();

    TMap<int64, TArray<int32>> DrawsByGroup;
    for (int32 i = 0; i < Frame.Draws.Num(); ++i)
    {
        const FFXSceneGeometryStream::FDrawRange& Draw = Frame.Draws[i];

        // Bot: The effect collector already took these. Sectioning them as well composites them twice.
        if (Draw.IsCustomPassDraw())
        {
            continue;
        }

        const int64 GroupKey = FFXSceneGroupKey::Make(Draw);
        const bool bFactsMoved = Groups.Record(GroupKey, Draw);

        // Bot: A static mesh is never rebuilt when cb0 moves; an animated threshold or tint reaches it
        // only by rebinding its material instance.
        if (Draw.bStaticGeometry)
        {
            if (bFactsMoved && bApplyMaterials && MaterialBinder && StaticMeshes.IsTrackedGroup(GroupKey))
            {
                MaterialBinder->Bind(GroupKey, Groups);
            }

            StaticMeshes.Accumulate(Draw, GroupKey);
            continue;
        }

        DrawsByGroup.FindOrAdd(GroupKey).Add(i);
    }

    StaticMeshes.BuildPending(
        Frame, Assembler, Groups,
        bApplyMaterials && MaterialBinder ? MaterialBinder.Get() : nullptr,
        CameraEye(), this);

    ++RebuildCounter;

    // Bot: Static groups own no section, so the stale-cache sweep would forget their material facts.
    for (int64 GroupKey : StaticMeshes.TrackedGroups())
    {
        LastUsedRebuildByGroupKey.Add(GroupKey, RebuildCounter);
    }

    // Bot: Guards a frame that carried nothing, not one whose draws all went to the custom pass - that
    // one still has to release the sections those draws used to own.
    if (Frame.Draws.Num() == 0)
    {
        return;
    }

    TArray<int64> RemovedGroups;
    for (const TPair<int64, FSectionState>& State : SectionsByGroupKey)
    {
        if (!DrawsByGroup.Contains(State.Key))
        {
            RemovedGroups.Add(State.Key);
        }
    }
    for (int64 GroupKey : RemovedGroups)
    {
        FSectionState Removed;
        SectionsByGroupKey.RemoveAndCopyValue(GroupKey, Removed);
        ReleaseSection(GroupKey, Removed);
        ++ChurnByGroupKey.FindOrAdd(GroupKey);
        if (MaterialBinder) MaterialBinder->CancelTextureRetry(GroupKey);
        Assembler.ForgetWeld(GroupKey);
    }

    for (const TPair<int64, TArray<int32>>& Group : DrawsByGroup)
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

FVector UFFXSceneGeometryComponent::CameraEye() const
{
    return FFXWorldTransform::Rotation().RotateVector(
        StreamCamera.GetEyePosition() * FFXWorldTransform::PositionScale);
}

UProceduralMeshComponent& UFFXSceneGeometryComponent::MeshForTier(bool bVolatile)
{
    return bVolatile ? *VolatileMesh.Get() : *this;
}

UProceduralMeshComponent& UFFXSceneGeometryComponent::MeshForSection(
    int64 GroupKey, const FSectionState& State)
{
    TWeakObjectPtr<UProceduralMeshComponent>* Mesh =
        State.bDedicated ? DedicatedMeshByGroupKey.Find(GroupKey) : nullptr;

    return Mesh && Mesh->IsValid() ? *Mesh->Get() : MeshForTier(State.bVolatile);
}

UProceduralMeshComponent* UFFXSceneGeometryComponent::FindOrCreateDedicatedMesh(int64 GroupKey)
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
        Owner, *FString::Printf(TEXT("FFXTranslucent_%lld"), GroupKey));

    Mesh->SetupAttachment(this);
    Mesh->RegisterComponent();
    Mesh->SetCastShadow(CastShadow);

    DedicatedMeshByGroupKey.Add(GroupKey, Mesh);
    return Mesh;
}

void UFFXSceneGeometryComponent::DestroyDedicatedMesh(int64 GroupKey)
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

void UFFXSceneGeometryComponent::ReleaseSection(int64 GroupKey, const FSectionState& State)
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
    TArray<int64> Pending = MaterialBinder->GroupsAwaitingTexture().Array();
    for (int64 GroupKey : Pending)
    {
        const FSectionState* State = SectionsByGroupKey.Find(GroupKey);
        if (!State)
        {
            // Bot: A static mesh's slots hold the group's material instance directly; rebinding it is
            // what puts the late texture on them.
            if (StaticMeshes.IsTrackedGroup(GroupKey)) MaterialBinder->Bind(GroupKey, Groups);
            else                                       MaterialBinder->CancelTextureRetry(GroupKey);
            continue;
        }

        ApplySectionMaterial(MeshForSection(GroupKey, *State), State->SectionIndex, GroupKey);
    }
}

void UFFXSceneGeometryComponent::PruneStaleCaches()
{
    constexpr uint64 kStaleAfterRebuilds = 20;

    TArray<int64> StaleGroupKeys;
    for (const TPair<int64, uint64>& LastUsed : LastUsedRebuildByGroupKey)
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

    for (int64 GroupKey : StaleGroupKeys)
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
    int64 GroupKey,
    TArrayView<const int32> DrawIndices)
{
    const int32 EmittedVertices = Assembler.Fill(
        Frame, GroupKey, DrawIndices, Groups.IsTranslucent(GroupKey), CameraEye());
    if (EmittedVertices == 0)
    {
        return 0;
    }

    // CreateMeshSection recreates the whole scene proxy; UpdateMeshSection patches just this one.
    const FProcMeshSection* Existing = TargetMesh.GetProcMeshSection(SectionIndex);
    if (Existing && Existing->ProcVertexBuffer.Num() == EmittedVertices)
    {
        TargetMesh.UpdateMeshSection_LinearColor(
            SectionIndex,
            Assembler.Positions(),
            Assembler.Normals(),
            Assembler.Uvs(),
            Assembler.Colors(),
            Assembler.Tangents(),
            /*bSRGBConversion*/ false);
    }
    else
    {
        TargetMesh.CreateMeshSection_LinearColor(
            SectionIndex,
            Assembler.Positions(),
            Assembler.Indices(),
            Assembler.Normals(),
            Assembler.Uvs(),
            Assembler.Colors(),
            Assembler.Tangents(),
            false);
    }

    ApplySectionMaterial(TargetMesh, SectionIndex, GroupKey);
    return EmittedVertices;
}

void UFFXSceneGeometryComponent::ApplySectionMaterial(
    UProceduralMeshComponent& TargetMesh, int32 SectionIndex, int64 GroupKey)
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
