#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SceneCapture/FFXSceneGeometryStream.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"
#include "FFXSceneGeometryComponent.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UFFXMirrorTexture;

// Draws FFX's captured scene geometry with its own textures, one mesh section per (texture, blend
// mode) group, rebuilt incrementally by content hash. The FFXWorldTransform map is baked into the
// vertices so the actor transform stays at identity.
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

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    TObjectPtr<UMaterialInterface> BaseMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    FName TextureParameterName = TEXT("baseColorTexture");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    TObjectPtr<UMaterialInterface> MaskedMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    TObjectPtr<UMaterialInterface> TranslucentMaterial;

    static constexpr const TCHAR* DefaultMaterialPath =
        TEXT("/Game/Materials/M_FFXBase.M_FFXBase");
    static constexpr const TCHAR* DefaultMaskedMaterialPath =
        TEXT("/Game/Materials/MI_FFXMasked.MI_FFXMasked");
    static constexpr const TCHAR* DefaultTranslucentMaterialPath =
        TEXT("/Game/Materials/MI_FFXTranslucent.MI_FFXTranslucent");

    // One material per FFX main effect, named after it. An upgraded replacement goes in a sibling
    // folder under the same leaf name, so swapping it in is a change of folder rather than a rename.
    static constexpr const TCHAR* VanillaMaterialFolder = TEXT("/Game/Materials/Vanilla/");

    static FString VanillaMaterialPathFor(EFFXMainShader Main)
    {
        const FString Asset = FString::Printf(TEXT("M_%s"), FFXMainShaderName(Main));
        return FString::Printf(TEXT("%s%s.%s"), VanillaMaterialFolder, *Asset, *Asset);
    }

    // Null when the main has no material authored yet. Misses are cached, so that costs one
    // LoadObject rather than one per draw.
    UMaterialInterface* FindVanillaMaterial(EFFXMainShader Main);

    UPROPERTY()
    TMap<uint8, TObjectPtr<UMaterialInterface>> VanillaMaterialByMain;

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
    };

    void RebuildFromFrame(const FFXSceneGeometryStream::FFrame& Frame);
    int32 BuildSection(const FFXSceneGeometryStream::FFrame& Frame, UProceduralMeshComponent& TargetMesh,
                       int32 SectionIndex, int32 GroupKey, TArrayView<const int32> DrawIndices);
    void ApplySectionMaterial(UProceduralMeshComponent& TargetMesh, int32 SectionIndex, int32 GroupKey);

    UProceduralMeshComponent& MeshForTier(bool bVolatile);
    int32 AllocateSectionIndex(bool bVolatile);
    void ReleaseSection(const FSectionState& State);

    struct FWeldTopology
    {
        TArray<int32> GroupIndexByVertex;
        int32  GroupCount      = 0;
        uint64 BuiltAtRebuild  = 0;
    };

    void RetryPendingTextures();

    void PruneStaleCaches();

    void GenerateNormals(int32 GroupKey);

    // Draws sharing a section must share a material, so the main shader is part of the key -
    // otherwise a ChrLit and a DefaultLit draw on the same texture would be merged.
    static constexpr int32 MainShaderKeyRange = 128;

    static int32 MakeGroupKey(int32 TextureId, FFXSceneGeometryStream::FDrawRange::EBlendMode BlendMode,
                              EFFXMainShader Main)
    {
        const int32 WithMain = (TextureId + 1) * MainShaderKeyRange + static_cast<int32>(Main);
        return WithMain * 4 + static_cast<int32>(BlendMode);
    }
    static int32 TextureIdFromGroupKey(int32 GroupKey) { return (GroupKey / 4) / MainShaderKeyRange - 1; }
    static FFXSceneGeometryStream::FDrawRange::EBlendMode BlendModeFromGroupKey(int32 GroupKey)
    {
        return static_cast<FFXSceneGeometryStream::FDrawRange::EBlendMode>(GroupKey % 4);
    }
    static EFFXMainShader MainFromGroupKey(int32 GroupKey)
    {
        return static_cast<EFFXMainShader>((GroupKey / 4) % MainShaderKeyRange);
    }

    TUniquePtr<FFXSceneGeometryStream> Stream;

    uint64 RebuildCounter = 0;
    TMap<int32, uint64> LastUsedRebuildByGroupKey;

    TMap<int32, FSectionState> SectionsByGroupKey;
    TArray<int32> FreeSectionIndices;
    int32 NextSectionIndex = 0;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> VolatileMesh;

    TMap<int32, int32> ChurnByGroupKey;

    TArray<int32> VolatileFreeSectionIndices;
    int32 VolatileNextSectionIndex = 0;

    TSet<int32> GroupsAwaitingTexture;
    int32 TicksSinceTextureRetry = 0;

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> MaterialsByGroupKey;

    UPROPERTY()
    TMap<int32, TObjectPtr<UFFXMirrorTexture>> TexturesByTextureId;

    TMap<int32, FWeldTopology> WeldByGroupKey;

    TArray<FVector>          ScratchPositions;
    TArray<int32>            ScratchIndices;
    TArray<FVector>          ScratchNormals;
    TArray<FVector2D>        ScratchUVs;
    TArray<FLinearColor>     ScratchColors;
    TArray<FProcMeshTangent> ScratchTangents;
    TArray<FVector>          ScratchFaceNormals;
    TArray<FVector>          ScratchWeldAccumulators;
};
