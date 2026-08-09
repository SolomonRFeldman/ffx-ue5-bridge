#include "SceneCapture/FFXSceneGeometryComponent.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "Hash/xxhash.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

UFFXSceneGeometryComponent::UFFXSceneGeometryComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;

    SetCastShadow(true);
}

void UFFXSceneGeometryComponent::BeginPlay()
{
    Super::BeginPlay();
    Stream = MakeUnique<FFXSceneGeometryStream>();

    if (AActor* Owner = GetOwner())
    {
        VolatileMesh = NewObject<UProceduralMeshComponent>(Owner, TEXT("FFXVolatileSections"));
        VolatileMesh->SetupAttachment(this);
        VolatileMesh->RegisterComponent();
        VolatileMesh->SetCastShadow(CastShadow);
    }

    if (!BaseMaterial)        BaseMaterial        = LoadObject<UMaterialInterface>(nullptr, DefaultMaterialPath);
    if (!MaskedMaterial)      MaskedMaterial      = LoadObject<UMaterialInterface>(nullptr, DefaultMaskedMaterialPath);
    if (!TranslucentMaterial) TranslucentMaterial = LoadObject<UMaterialInterface>(nullptr, DefaultTranslucentMaterialPath);

    if (!BaseMaterial)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("FFXBridge: [scene-geo] '%s' could not be loaded; geometry will render with the engine default."),
            DefaultMaterialPath);
    }
}

UMaterialInterface* UFFXSceneGeometryComponent::FindVanillaMaterial(
    EFFXMainShader Main, EVanillaVariant Variant)
{
    if (Main == EFFXMainShader::Unknown) return nullptr;

    const int32 Key = static_cast<int32>(Main) | (static_cast<int32>(Variant) << 8);
    if (TObjectPtr<UMaterialInterface>* Cached = VanillaMaterialByVariant.Find(Key))
    {
        return Cached->Get();
    }

    UMaterialInterface* Loaded =
        LoadObject<UMaterialInterface>(nullptr, *VanillaMaterialPathFor(Main, Variant));

    VanillaMaterialByVariant.Add(Key, Loaded);
    return Loaded;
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
        const float* Block = Frame.CameraBlock;
        StreamCamera.ViewUp        = FVector( Block[20],  Block[21],  Block[22]);
        StreamCamera.ViewForward   = FVector(-Block[24], -Block[25], -Block[26]);
        StreamCamera.EyePosition   = FVector(Block[12], Block[13], Block[14]);
        StreamCamera.ProjectionM00 = Block[32];
        ++StreamCameraRevision;
    }

    RebuildFromFrame(Frame);
}

void UFFXSceneGeometryComponent::RebuildFromFrame(const FFXSceneGeometryStream::FFrame& Frame)
{
    if (Frame.Positions.Num() < 3)
    {
        return;
    }

    TMap<int32, TArray<int32>> DrawsByGroup;
    for (int32 i = 0; i < Frame.Draws.Num(); ++i)
    {
        const FFXSceneGeometryStream::FDrawRange& Draw = Frame.Draws[i];
        const int32 GroupKey = MakeGroupKey(Draw);
        DrawsByGroup.FindOrAdd(GroupKey).Add(i);
        MaterialColourByGroupKey.Add(GroupKey, Draw.MaterialColour);
        AlphaThresholdByGroupKey.Add(GroupKey, Draw.AlphaThreshold);
        AlphaBlendingByGroupKey.Add(GroupKey, Draw.bAlphaBlending);

        if (Draw.bHasAnimLayers)
        {
            FAnimLayers& Anim = AnimLayersByGroupKey.FindOrAdd(GroupKey);
            Anim.bPresent = true;
            for (int32 Layer = 0; Layer < FFXSceneGeometryStream::FDrawRange::AnimLayerCount; ++Layer)
            {
                Anim.Layers[Layer] = Draw.AnimLayers[Layer];
            }
        }
    }

    ++RebuildCounter;

    if (DrawsByGroup.Num() == 0)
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
        ReleaseSection(Removed);
        ++ChurnByGroupKey.FindOrAdd(GroupKey);
        GroupsAwaitingTexture.Remove(GroupKey);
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
        const bool bVolatile = ChurnByGroupKey.FindRef(Group.Key) >= 2 && VolatileMesh != nullptr;

        if (State && State->bVolatile != bVolatile)
        {
            ReleaseSection(*State);
            SectionsByGroupKey.Remove(Group.Key);
            State = nullptr;
        }

        const bool bReusingSection = State != nullptr;
        const int32 SectionIndex = bReusingSection ? State->SectionIndex : AllocateSectionIndex(bVolatile);
        const int32 Emitted = BuildSection(Frame, MeshForTier(bVolatile), SectionIndex, Group.Key, Group.Value);

        if (Emitted == 0 && !bReusingSection)
        {
            (bVolatile ? VolatileFreeSectionIndices : FreeSectionIndices).Add(SectionIndex);
            continue;
        }

        FSectionState& NewState = SectionsByGroupKey.FindOrAdd(Group.Key);
        NewState.SectionIndex    = SectionIndex;
        NewState.GroupHash       = GroupHash;
        NewState.EmittedVertices = Emitted;
        NewState.bVolatile       = bVolatile;
    }

    PruneStaleCaches();
}

UProceduralMeshComponent& UFFXSceneGeometryComponent::MeshForTier(bool bVolatile)
{
    return bVolatile ? static_cast<UProceduralMeshComponent&>(*VolatileMesh) : *this;
}

int32 UFFXSceneGeometryComponent::AllocateSectionIndex(bool bVolatile)
{
    if (bVolatile)
    {
        return VolatileFreeSectionIndices.Num() > 0 ? VolatileFreeSectionIndices.Pop() : VolatileNextSectionIndex++;
    }
    return FreeSectionIndices.Num() > 0 ? FreeSectionIndices.Pop() : NextSectionIndex++;
}

void UFFXSceneGeometryComponent::ReleaseSection(const FSectionState& State)
{
    MeshForTier(State.bVolatile).ClearMeshSection(State.SectionIndex);
    (State.bVolatile ? VolatileFreeSectionIndices : FreeSectionIndices).Add(State.SectionIndex);
}

void UFFXSceneGeometryComponent::RetryPendingTextures()
{
    TArray<int32> Pending = GroupsAwaitingTexture.Array();
    for (int32 GroupKey : Pending)
    {
        const FSectionState* State = SectionsByGroupKey.Find(GroupKey);
        if (!State)
        {
            GroupsAwaitingTexture.Remove(GroupKey);
            continue;
        }

        ApplySectionMaterial(MeshForTier(State->bVolatile), State->SectionIndex, GroupKey);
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
        MaterialsByGroupKey.Remove(GroupKey);
        LastUsedRebuildByGroupKey.Remove(GroupKey);
        GroupsAwaitingTexture.Remove(GroupKey);
    }

    TSet<int32> LiveTextureIds;
    for (const TPair<int32, TObjectPtr<UMaterialInstanceDynamic>>& Cached : MaterialsByGroupKey)
    {
        LiveTextureIds.Add(TextureIdFromGroupKey(Cached.Key));
    }

    TArray<int32> StaleTextureIds;
    for (const TPair<int32, TObjectPtr<UFFXMirrorTexture>>& Held : TexturesByTextureId)
    {
        if (!LiveTextureIds.Contains(Held.Key))
        {
            StaleTextureIds.Add(Held.Key);
        }
    }
    for (int32 TextureId : StaleTextureIds)
    {
        TexturesByTextureId.Remove(TextureId);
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
    for (int32 Triangle = 0; Triangle * 3 + 2 < EmittedVertices; ++Triangle)
    {
        const int32 Base = Triangle * 3;
        ScratchIndices.Add(Base + 0);
        ScratchIndices.Add(Base + 1);
        ScratchIndices.Add(Base + 2);
    }

    GenerateNormals(GroupKey);

    // In-place update when the vertex count is unchanged: CreateMeshSection recreates the whole
    // scene proxy (every section re-uploaded), UpdateMeshSection patches only this section.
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
    using EBlendMode = FFXSceneGeometryStream::FDrawRange::EBlendMode;

    if (!bApplyMaterials)
    {
        TargetMesh.SetMaterial(SectionIndex, nullptr);
        return;
    }

    const int32      TextureId = TextureIdFromGroupKey(GroupKey);
    const EBlendMode BlendMode = BlendModeFromGroupKey(GroupKey);

    // A blended pass that never clips is genuinely translucent; everything else is masked.
    const bool bBlends = AlphaBlendingByGroupKey.FindRef(GroupKey)
                      && AlphaThresholdByGroupKey.FindRef(GroupKey) <= 0.0f;

    const EFFXMainShader  Main    = MainFromGroupKey(GroupKey);
    const EVanillaVariant Variant = VanillaVariantFor(bBlends, DoubleSidedFromGroupKey(GroupKey));

    UMaterialInterface* Source = FindVanillaMaterial(Main, Variant);
    if (!Source && Variant != EVanillaVariant::Base)
    {
        Source = FindVanillaMaterial(Main, EVanillaVariant::Base);
    }

    if (!Source)
    {
        Source =
              (BlendMode == EBlendMode::Translucent && TranslucentMaterial) ? TranslucentMaterial
            : (BlendMode == EBlendMode::AlphaTested && MaskedMaterial)      ? MaskedMaterial
            :                                                                 BaseMaterial;
    }

    if (!Source)
    {
        return;
    }

    UMaterialInstanceDynamic* Instance = nullptr;

    if (TObjectPtr<UMaterialInstanceDynamic>* Cached = MaterialsByGroupKey.Find(GroupKey))
    {
        Instance = Cached->Get();
    }

    if (!Instance)
    {
        Instance = UMaterialInstanceDynamic::Create(Source, this);
        if (!Instance)
        {
            return;
        }

        MaterialsByGroupKey.Add(GroupKey, Instance);
    }

    if (const FLinearColor* Colour = MaterialColourByGroupKey.Find(GroupKey))
    {
        Instance->SetVectorParameterValue(MaterialColourParameterName, *Colour);
    }

    // A zero threshold never clips, so materials that set none get the default instead.
    const float Threshold = AlphaThresholdByGroupKey.FindRef(GroupKey);
    Instance->SetScalarParameterValue(
        AlphaThresholdParameterName, Threshold > 0.0f ? Threshold : DefaultAlphaThreshold);

    if (TextureId != INDEX_NONE)
    {
        if (UFFXMirrorTexture* Texture = ResolveMirrorTexture(TextureId))
        {
            Instance->SetTextureParameterValue(TextureParameterName, Texture);
            GroupsAwaitingTexture.Remove(GroupKey);
        }
        else
        {
            GroupsAwaitingTexture.Add(GroupKey);
        }
    }

    ApplyAnimLayers(*Instance, GroupKey);

    TargetMesh.SetMaterial(SectionIndex, Instance);
}

UFFXMirrorTexture* UFFXSceneGeometryComponent::ResolveMirrorTexture(int32 TextureId)
{
    if (TextureId == INDEX_NONE) return nullptr;

    if (TObjectPtr<UFFXMirrorTexture>* Held = TexturesByTextureId.Find(TextureId))
    {
        return Held->Get();
    }

    UFFXMirrorTexture* Opened = FFXSceneTextureLibrary::OpenSharedTexture(TextureId, this);
    if (Opened)
    {
        TexturesByTextureId.Add(TextureId, Opened);
    }
    return Opened;
}

// Weights are always written, texture and rect only when the layer resolves - a layer whose texture
// has not arrived yet stays at weight 0 rather than stamping the previous layer's patch.
void UFFXSceneGeometryComponent::ApplyAnimLayers(UMaterialInstanceDynamic& Instance, int32 GroupKey)
{
    using FDrawRange = FFXSceneGeometryStream::FDrawRange;

    // Names are fixed per layer; building them per section would allocate on every rebuild.
    if (AnimParameterNames.Num() != FDrawRange::AnimLayerCount)
    {
        AnimParameterNames.SetNum(FDrawRange::AnimLayerCount);
        for (int32 Layer = 0; Layer < FDrawRange::AnimLayerCount; ++Layer)
        {
            const FString Suffix = FString::FromInt(Layer + 1);
            AnimParameterNames[Layer].Texture = FName(*(AnimTextureParameterPrefix.ToString() + Suffix));
            AnimParameterNames[Layer].Rect    = FName(*(AnimRectParameterPrefix.ToString() + Suffix));
            AnimParameterNames[Layer].Weight  = FName(*(AnimWeightParameterPrefix.ToString() + Suffix));
        }
    }

    const FAnimLayers* Anim = AnimLayersByGroupKey.Find(GroupKey);

    for (int32 Layer = 0; Layer < FDrawRange::AnimLayerCount; ++Layer)
    {
        const FAnimParameterNames& Names = AnimParameterNames[Layer];
        float Weight = 0.0f;

        if (Anim && Anim->bPresent)
        {
            const FDrawRange::FAnimLayer& Source = Anim->Layers[Layer];
            if (UFFXMirrorTexture* Texture = ResolveMirrorTexture(Source.TextureId))
            {
                Instance.SetTextureParameterValue(Names.Texture, Texture);
                Instance.SetVectorParameterValue(
                    Names.Rect,
                    FLinearColor(Source.Rect.X, Source.Rect.Y, Source.Rect.Z, Source.Rect.W));
                Weight = Source.Weight;
            }
        }

        Instance.SetScalarParameterValue(Names.Weight, Weight);
    }
}
