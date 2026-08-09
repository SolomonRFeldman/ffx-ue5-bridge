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
    FName MaterialColourParameterName = TEXT("MaterialColour");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    FName AlphaThresholdParameterName = TEXT("AlphaThreshold");

    // Suffixed 1-6 per layer, e.g. AnimTexture1 / AnimRect1 / AnimLayer1.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    FName AnimTextureParameterPrefix = TEXT("AnimTexture");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    FName AnimRectParameterPrefix = TEXT("AnimRect");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    FName AnimWeightParameterPrefix = TEXT("AnimLayer");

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

    // One material per FFX main effect, named after it. Replacements go in a sibling folder under
    // the same leaf name.
    static constexpr const TCHAR* VanillaMaterialFolder = TEXT("/Game/Materials/Vanilla/");

    // Blend mode and two-sidedness are static material properties in UE - a runtime MID cannot
    // change either - so each combination is its own authored instance beside the base material.
    enum class EVanillaVariant : uint8
    {
        Base                 = 0,
        Translucent          = 1,
        TwoSided             = 2,
        TranslucentTwoSided  = 3,
    };

    static FString VanillaMaterialPathFor(EFFXMainShader Main, EVanillaVariant Variant)
    {
        const TCHAR* Suffix =
              Variant == EVanillaVariant::Translucent         ? TEXT("_Translucent")
            : Variant == EVanillaVariant::TwoSided            ? TEXT("_TwoSided")
            : Variant == EVanillaVariant::TranslucentTwoSided ? TEXT("_Translucent_TwoSided")
            :                                                   TEXT("");

        const FString Asset = Variant == EVanillaVariant::Base
            ? FString::Printf(TEXT("M_%s"), FFXMainShaderName(Main))
            : FString::Printf(TEXT("MI_%s%s"), FFXMainShaderName(Main), Suffix);

        return FString::Printf(TEXT("%s%s.%s"), VanillaMaterialFolder, *Asset, *Asset);
    }

    static EVanillaVariant VanillaVariantFor(bool bTranslucent, bool bTwoSided)
    {
        return static_cast<EVanillaVariant>((bTranslucent ? 1 : 0) | (bTwoSided ? 2 : 0));
    }

    // Null when the main has no material authored yet; misses are cached.
    UMaterialInterface* FindVanillaMaterial(EFFXMainShader Main, EVanillaVariant Variant);

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInterface>> VanillaMaterialByVariant;

    TMap<int32, FLinearColor> MaterialColourByGroupKey;
    TMap<int32, float> AlphaThresholdByGroupKey;

    // Clipping and blending are independent: the discard decides masked-vs-opaque, the blend state
    // decides translucent. Neither one alone is the whole answer.
    TMap<int32, bool>  DiscardsByGroupKey;
    TMap<int32, bool>  AlphaBlendingByGroupKey;

    // CHR_TEXTURE_ANIMATION layers, refreshed per rebuild so blink weights track the game.
    struct FAnimLayers
    {
        FFXSceneGeometryStream::FDrawRange::FAnimLayer
            Layers[FFXSceneGeometryStream::FDrawRange::AnimLayerCount];
        bool bPresent = false;
    };

    TMap<int32, FAnimLayers> AnimLayersByGroupKey;

    struct FAnimParameterNames
    {
        FName Texture;
        FName Rect;
        FName Weight;
    };

    TArray<FAnimParameterNames> AnimParameterNames;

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
    UFFXMirrorTexture* ResolveMirrorTexture(int32 TextureId);
    void ApplyAnimLayers(UMaterialInstanceDynamic& Instance, int32 GroupKey);

    UProceduralMeshComponent& MeshForTier(bool bVolatile);
    UProceduralMeshComponent& MeshForSection(int32 GroupKey, const FSectionState& State);
    UProceduralMeshComponent* FindOrCreateDedicatedMesh(int32 GroupKey);
    void DestroyDedicatedMesh(int32 GroupKey);
    bool IsTranslucentGroup(int32 GroupKey) const;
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

    // Draws sharing a section share a material, so cb0-derived identity is part of the key.
    // Runtime blend state is not: FFX toggles blending for fades.
    // Layout: [tex:15][main:7][blend:2][doubleSided:1][thrq:6].
    static int32 MakeGroupKey(const FFXSceneGeometryStream::FDrawRange& Draw)
    {
        const int32 ThresholdQ = FMath::Clamp(FMath::RoundToInt(Draw.AlphaThreshold * 63.0f), 0, 63);
        return ((Draw.TextureId + 1) << 16)
             | (static_cast<int32>(Draw.MainShader) << 9)
             | (static_cast<int32>(Draw.BlendMode) << 7)
             | ((Draw.bDoubleSided ? 1 : 0) << 6)
             | ThresholdQ;
    }
    static int32 TextureIdFromGroupKey(int32 GroupKey) { return (GroupKey >> 16) - 1; }
    static bool  DoubleSidedFromGroupKey(int32 GroupKey) { return (GroupKey & (1 << 6)) != 0; }
    static FFXSceneGeometryStream::FDrawRange::EBlendMode BlendModeFromGroupKey(int32 GroupKey)
    {
        return static_cast<FFXSceneGeometryStream::FDrawRange::EBlendMode>((GroupKey >> 7) & 3);
    }
    static EFFXMainShader MainFromGroupKey(int32 GroupKey)
    {
        return static_cast<EFFXMainShader>((GroupKey >> 9) & 0x7F);
    }

    TUniquePtr<FFXSceneGeometryStream> Stream;

    uint64 RebuildCounter = 0;
    TMap<int32, uint64> LastUsedRebuildByGroupKey;

    TMap<int32, FSectionState> SectionsByGroupKey;
    TArray<int32> FreeSectionIndices;
    int32 NextSectionIndex = 0;

    UPROPERTY()
    TObjectPtr<UProceduralMeshComponent> VolatileMesh;

    // One component per translucent group, so each is a primitive UE can sort independently.
    UPROPERTY()
    TMap<int32, TObjectPtr<UProceduralMeshComponent>> DedicatedMeshByGroupKey;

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

    // Back-to-front triangle order for translucent sections, rebuilt with the section.
    TArray<int32>            ScratchTriangleOrder;
    TArray<double>           ScratchTriangleDepth;
};
