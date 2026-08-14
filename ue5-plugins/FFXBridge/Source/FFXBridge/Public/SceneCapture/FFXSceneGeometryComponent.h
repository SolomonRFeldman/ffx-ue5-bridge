#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SceneCapture/FFXSceneGeometryStream.h"
#include "SceneCapture/FFXSceneGroupTable.h"
#include "FFXSceneGeometryComponent.generated.h"

class UFFXSceneMaterialBinder;

// Draws FFX's captured scene geometry with its own textures, one mesh section per draw group,
// rebuilt incrementally by content hash. The FFXWorldTransform map is baked into the vertices so
// the actor transform stays at identity. Group identity lives in FFXSceneGroupKey, the material a
// group draws with in UFFXSceneMaterialBinder.
UCLASS(ClassGroup = (FFX), meta = (BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXSceneGeometryComponent : public UProceduralMeshComponent
{
    GENERATED_BODY()

public:
    UFFXSceneGeometryComponent(const FObjectInitializer& ObjectInitializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry", meta = (ClampMin = "0.0", ClampMax = "180.0"))
    float SmoothingAngle = 60.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    bool bApplyMaterials = true;

    // Not EditAnywhere: inline expansion walks every MID and mirror texture it outers.
    UPROPERTY(Instanced)
    TObjectPtr<UFFXSceneMaterialBinder> MaterialBinder;

    struct FStreamCamera
    {
        FVector ViewUp       = FVector::UpVector;
        FVector ViewForward  = FVector::ForwardVector;
        FVector EyePosition  = FVector::ZeroVector;
        double  ProjectionM00 = 0.0;
    };

    bool GetStreamCamera(FStreamCamera& OutCamera, int64& InOutRevision) const
    {
        if (InOutRevision >= StreamCameraRevision)
        {
            return false;
        }
        OutCamera      = StreamCamera;
        InOutRevision  = StreamCameraRevision;
        return true;
    }

private:
    FStreamCamera StreamCamera;
    int64 StreamCameraRevision = 0;

    struct FSectionState
    {
        int32  SectionIndex    = 0;
        uint64 GroupHash       = 0;
        int32  EmittedVertices = 0;
        bool   bVolatile       = false;

        // Own component, so UE can sort it: translucency sorts per primitive, never per section.
        bool   bDedicated      = false;
    };

    void RebuildFromFrame(const FFXSceneGeometryStream::FFrame& Frame);
    int32 BuildSection(const FFXSceneGeometryStream::FFrame& Frame, UProceduralMeshComponent& TargetMesh,
                       int32 SectionIndex, int32 GroupKey, TArrayView<const int32> DrawIndices);
    void ApplySectionMaterial(UProceduralMeshComponent& TargetMesh, int32 SectionIndex, int32 GroupKey);

    UProceduralMeshComponent& MeshForTier(bool bVolatile);
    UProceduralMeshComponent& MeshForSection(int32 GroupKey, const FSectionState& State);
    UProceduralMeshComponent* FindOrCreateDedicatedMesh(int32 GroupKey);
    void DestroyDedicatedMesh(int32 GroupKey);
    int32 AllocateSectionIndex(bool bVolatile);
    void ReleaseSection(int32 GroupKey, const FSectionState& State);

    struct FWeldTopology
    {
        TArray<int32> GroupIndexByVertex;
        int32  GroupCount      = 0;
        uint64 BuiltAtRebuild  = 0;
    };

    void RetryPendingTextures();

    void PruneStaleCaches();

    void GenerateNormals(int32 GroupKey);

    TUniquePtr<FFXSceneGeometryStream> Stream;

    FFXSceneGroupTable Groups;

    uint64 RebuildCounter = 0;
    TMap<int32, uint64> LastUsedRebuildByGroupKey;

    TMap<int32, FSectionState> SectionsByGroupKey;
    TArray<int32> FreeSectionIndices;
    int32 NextSectionIndex = 0;

    // Unreflected: AttachParent points back here, and a reflected pointer down cycles the
    // Details panel into a stack overflow. OwnedComponents already roots them.
    TWeakObjectPtr<UProceduralMeshComponent> VolatileMesh;

    // One component per translucent group, so each is a primitive UE can sort independently.
    TMap<int32, TWeakObjectPtr<UProceduralMeshComponent>> DedicatedMeshByGroupKey;

    TMap<int32, int32> ChurnByGroupKey;

    TArray<int32> VolatileFreeSectionIndices;
    int32 VolatileNextSectionIndex = 0;

    int32 TicksSinceTextureRetry = 0;

    TMap<int32, FWeldTopology> WeldByGroupKey;

    TArray<FVector>          ScratchPositions;
    TArray<int32>            ScratchIndices;
    TArray<FVector>          ScratchNormals;
    TArray<FVector2D>        ScratchUVs;
    TArray<FLinearColor>     ScratchColors;
    TArray<FProcMeshTangent> ScratchTangents;
    TArray<FVector>          ScratchFaceNormals;
    TArray<FVector>          ScratchWeldAccumulators;

    // Back-to-front triangle order for translucent sections, rebuilt with the section.
    TArray<int32>            ScratchTriangleOrder;
    TArray<double>           ScratchTriangleDepth;
};
