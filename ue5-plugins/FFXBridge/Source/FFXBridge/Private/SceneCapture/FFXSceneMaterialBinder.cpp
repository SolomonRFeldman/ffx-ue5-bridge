#include "SceneCapture/FFXSceneMaterialBinder.h"

#include "FFXMirrorTexture.h"
#include "SceneCapture/FFXSceneGeometryStream.h"
#include "SceneCapture/FFXSceneGroupKey.h"
#include "SceneCapture/FFXSceneGroupTable.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

void UFFXSceneMaterialBinder::LoadDefaultMaterials()
{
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

UMaterialInterface* UFFXSceneMaterialBinder::FindVanillaMaterial(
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

UMaterialInterface* UFFXSceneMaterialBinder::ResolveSourceMaterial(int64 GroupKey, bool bTranslucent)
{
    using EBlendMode = FFXSceneGeometryStream::FDrawRange::EBlendMode;

    const EFFXMainShader  Main    = FFXSceneGroupKey::Main(GroupKey);
    const EVanillaVariant Variant =
        VanillaVariantFor(bTranslucent, FFXSceneGroupKey::DoubleSided(GroupKey));

    if (UMaterialInterface* Authored = FindVanillaMaterial(Main, Variant))
    {
        return Authored;
    }

    if (Variant != EVanillaVariant::Base)
    {
        if (UMaterialInterface* Fallback = FindVanillaMaterial(Main, EVanillaVariant::Base))
        {
            // Bot: Said once per main+variant; falling back silently is how missing variants go unnoticed.
            const int32 MissKey = static_cast<int32>(Main) | (static_cast<int32>(Variant) << 8);
            bool bAlreadyReported = false;
            ReportedVariantMisses.Add(MissKey, &bAlreadyReported);
            if (!bAlreadyReported)
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("FFXBridge: [scene-geo] no '%s' authored; those groups draw with %s instead."),
                    *VanillaMaterialPathFor(Main, Variant),
                    *VanillaMaterialPathFor(Main, EVanillaVariant::Base));
            }
            return Fallback;
        }
    }

    const EBlendMode BlendMode = FFXSceneGroupKey::BlendMode(GroupKey);
    return (BlendMode == EBlendMode::Translucent && TranslucentMaterial) ? TranslucentMaterial
         : (BlendMode == EBlendMode::AlphaTested && MaskedMaterial)      ? MaskedMaterial
         :                                                                 BaseMaterial;
}

UMaterialInstanceDynamic* UFFXSceneMaterialBinder::Bind(
    int64 GroupKey, const FFXSceneGroupTable& Groups)
{
    // Same rule the mesh routing uses, so material and primitive can never disagree.
    UMaterialInterface* Source =
        ResolveSourceMaterial(GroupKey, Groups.IsTranslucent(GroupKey));
    if (!Source)
    {
        return nullptr;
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
            return nullptr;
        }

        MaterialsByGroupKey.Add(GroupKey, Instance);
    }

    if (const FLinearColor* Colour = Groups.MaterialColour(GroupKey))
    {
        Instance->SetVectorParameterValue(MaterialColourParameterName, *Colour);
    }

    // FFX's own value, unmodified: zero means the pass never clips.
    Instance->SetScalarParameterValue(AlphaThresholdParameterName, Groups.AlphaThreshold(GroupKey));

    const int32 TextureId = FFXSceneGroupKey::TextureId(GroupKey);
    if (TextureId != INDEX_NONE)
    {
        if (UFFXMirrorTexture* Texture = ResolveMirrorTexture(TextureId))
        {
            Instance->SetTextureParameterValue(TextureParameterName, Texture);
            AwaitingTexture.Remove(GroupKey);
        }
        else
        {
            AwaitingTexture.Add(GroupKey);
        }
    }

    ApplyAnimLayers(*Instance, Groups, GroupKey);
    return Instance;
}

void UFFXSceneMaterialBinder::CancelTextureRetry(int64 GroupKey)
{
    AwaitingTexture.Remove(GroupKey);
}

void UFFXSceneMaterialBinder::Forget(int64 GroupKey)
{
    MaterialsByGroupKey.Remove(GroupKey);
    AwaitingTexture.Remove(GroupKey);
}

void UFFXSceneMaterialBinder::PruneUnreferencedTextures()
{
    TSet<int32> LiveTextureIds = EffectLiveTextureIds;
    EffectLiveTextureIds.Reset();
    for (const TPair<int64, TObjectPtr<UMaterialInstanceDynamic>>& Cached : MaterialsByGroupKey)
    {
        LiveTextureIds.Add(FFXSceneGroupKey::TextureId(Cached.Key));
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

UFFXMirrorTexture* UFFXSceneMaterialBinder::ResolveMirrorTexture(int32 TextureId)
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

// Weights always written, texture and rect only when the layer resolves - an unarrived texture
// stays at weight 0 rather than stamping the previous layer's patch.
void UFFXSceneMaterialBinder::ApplyAnimLayers(
    UMaterialInstanceDynamic& Instance, const FFXSceneGroupTable& Groups, int64 GroupKey)
{
    using FDrawRange = FFXSceneGeometryStream::FDrawRange;

    // Built once; per-section would allocate every rebuild.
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

    const FFXSceneGroupTable::FAnimLayers* Anim = Groups.AnimLayers(GroupKey);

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
