#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SceneCapture/FFXSceneGeometryAssembler.h"
#include "SceneCapture/FFXSceneGeometryStream.h"
#include "SceneCapture/FFXSceneGroupTable.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "SceneCapture/StaticMesh/FFXStaticMeshSet.h"
#include "FFXSceneGeometryComponent.generated.h"

class UFFXSceneMaterialBinder;

// Draws FFX's captured scene geometry with its own textures, one mesh section per draw group,
// rebuilt incrementally by content hash. The FFXWorldTransform map is baked into the vertices so
// the actor transform stays at identity. Group identity lives in FFXSceneGroupKey, the material a
// group draws with in UFFXSceneMaterialBinder, geometry assembly in FFXSceneGeometryAssembler and
// static meshes in FFXStaticMeshSet.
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

    const FFXStreamCamera& GetStreamCamera() const { return StreamCamera; }

private:
    FFXStreamCamera StreamCamera;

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
                       int32 SectionIndex, int64 GroupKey, TArrayView<const int32> DrawIndices);
    void ApplySectionMaterial(UProceduralMeshComponent& TargetMesh, int32 SectionIndex, int64 GroupKey);

    UProceduralMeshComponent& MeshForTier(bool bVolatile);
    UProceduralMeshComponent& MeshForSection(int64 GroupKey, const FSectionState& State);
    UProceduralMeshComponent* FindOrCreateDedicatedMesh(int64 GroupKey);
    void DestroyDedicatedMesh(int64 GroupKey);
    int32 AllocateSectionIndex(bool bVolatile);
    void ReleaseSection(int64 GroupKey, const FSectionState& State);

    void RetryPendingTextures();

    void PruneStaleCaches();

    FVector CameraEye() const;

    // Bot: Registered once; the renderer lives on the view-extension list, not in the component tree.
    TSharedPtr<class FFXEffectRenderer, ESPMode::ThreadSafe> EffectRenderer;

    TUniquePtr<FFXSceneGeometryStream> Stream;

    FFXSceneGroupTable Groups;

    FFXSceneGeometryAssembler Assembler;

    FFXStaticMeshSet StaticMeshes;

    uint64 RebuildCounter = 0;
    TMap<int64, uint64> LastUsedRebuildByGroupKey;

    TMap<int64, FSectionState> SectionsByGroupKey;
    TArray<int32> FreeSectionIndices;
    int32 NextSectionIndex = 0;

    // Unreflected: AttachParent points back here, and a reflected pointer down cycles the
    // Details panel into a stack overflow. OwnedComponents already roots them.
    TWeakObjectPtr<UProceduralMeshComponent> VolatileMesh;

    // One component per translucent group, so each is a primitive UE can sort independently.
    TMap<int64, TWeakObjectPtr<UProceduralMeshComponent>> DedicatedMeshByGroupKey;

    TMap<int64, int32> ChurnByGroupKey;

    TArray<int32> VolatileFreeSectionIndices;
    int32 VolatileNextSectionIndex = 0;

    int32 TicksSinceTextureRetry = 0;
};
