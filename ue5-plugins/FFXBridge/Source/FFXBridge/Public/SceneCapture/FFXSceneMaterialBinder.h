#pragma once

#include "CoreMinimal.h"
#include "FFXMaterials/FFXMainShader.g.h"
#include "SceneCapture/FFXSceneGeometryStream.h"
#include "FFXSceneMaterialBinder.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UFFXMirrorTexture;
class FFXSceneGroupTable;

// One authored asset per FFX main effect, wrapped in a per-group MID.
UCLASS(EditInlineNew, DefaultToInstanced)
class FFXBRIDGE_API UFFXSceneMaterialBinder : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    TObjectPtr<UMaterialInterface> BaseMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    TObjectPtr<UMaterialInterface> MaskedMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Geometry|Materials")
    TObjectPtr<UMaterialInterface> TranslucentMaterial;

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

    static constexpr const TCHAR* DefaultMaterialPath =
        TEXT("/Game/Materials/M_FFXBase.M_FFXBase");
    static constexpr const TCHAR* DefaultMaskedMaterialPath =
        TEXT("/Game/Materials/MI_FFXMasked.MI_FFXMasked");
    static constexpr const TCHAR* DefaultTranslucentMaterialPath =
        TEXT("/Game/Materials/MI_FFXTranslucent.MI_FFXTranslucent");

    // Replacements go in a sibling folder under the same leaf name.
    static constexpr const TCHAR* VanillaMaterialFolder = TEXT("/Game/Materials/Vanilla/");

    // Blend mode and two-sidedness are static in UE - a runtime MID cannot change either - so each
    // combination is its own authored instance.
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

    void LoadDefaultMaterials();

    // Null when nothing resolves. A group whose texture has not been published yet still binds,
    // and stays in GroupsAwaitingTexture until it does.
    UMaterialInstanceDynamic* Bind(int64 GroupKey, const FFXSceneGroupTable& Groups);

    const TSet<int64>& GroupsAwaitingTexture() const { return AwaitingTexture; }

    // Keeps the MID cached - groups come back, and rebuilding one costs more than holding it.
    void CancelTextureRetry(int64 GroupKey);

    void Forget(int64 GroupKey);
    void PruneUnreferencedTextures();

    // Null when the main has no material authored yet; misses are cached.
    UMaterialInterface* FindVanillaMaterial(EFFXMainShader Main, EVanillaVariant Variant);

    // Bot: The effect pass binds the mirror straight to its own shader, so PruneUnreferencedTextures
    // cannot see the usage through MaterialsByGroupKey. Resolving marks the id live until the
    // next prune - hence Touch, not Find.
    UFFXMirrorTexture* TouchEffectTexture(int32 TextureId)
    {
        EffectLiveTextureIds.Add(TextureId);
        return ResolveMirrorTexture(TextureId);
    }

private:
    UFFXMirrorTexture* ResolveMirrorTexture(int32 TextureId);
    void ApplyAnimLayers(UMaterialInstanceDynamic& Instance, const FFXSceneGroupTable& Groups, int64 GroupKey);

    UMaterialInterface* ResolveSourceMaterial(int64 GroupKey, bool bTranslucent);

    struct FAnimParameterNames
    {
        FName Texture;
        FName Rect;
        FName Weight;
    };

    TArray<FAnimParameterNames> AnimParameterNames;

    UPROPERTY()
    TMap<int32, TObjectPtr<UMaterialInterface>> VanillaMaterialByVariant;

    UPROPERTY()
    TMap<int64, TObjectPtr<UMaterialInstanceDynamic>> MaterialsByGroupKey;

    UPROPERTY()
    TMap<int32, TObjectPtr<UFFXMirrorTexture>> TexturesByTextureId;

    TSet<int64> AwaitingTexture;

    TSet<int32> ReportedVariantMisses;

    // Bot: Effect textures reach no material, so their liveness has to be recorded as they are used.
    TSet<int32> EffectLiveTextureIds;
};
