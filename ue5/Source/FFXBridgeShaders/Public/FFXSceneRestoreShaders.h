#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "SceneView.h"
#include "ShaderParameterStruct.h"

// Bot: Puts FFX's full resolution pixels back where UE5 shows FFX's mirrored scene (Shaders/FFXSceneRestore.usf). Declared
// in this module because shader types must register before the shader system starts.

BEGIN_SHADER_PARAMETER_STRUCT(FFFXMirroredSceneParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXColour)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXDepth)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXTransparentDepth)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXWaterOverWhite)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXDrawnDepth)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXSampler)
    SHADER_PARAMETER(FVector3f, FFXDepthMapping)
    SHADER_PARAMETER_TEXTURE(Texture3D, DisplayInverse)
    SHADER_PARAMETER_SAMPLER(SamplerState, DisplayInverseSampler)
    SHADER_PARAMETER(float, VignetteIntensity)
    SHADER_PARAMETER(FVector2f, VignetteCentre)
    SHADER_PARAMETER(FVector3f, VignetteColour)
    SHADER_PARAMETER(FVector3f, SceneColourTint)
    SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<float4>, EyeAdaptation)
    SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FFFXFindShownParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_STRUCT_INCLUDE(FFFXMirroredSceneParameters, Mirrored)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepth)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneColour)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SeparateTranslucency)
    SHADER_PARAMETER_SAMPLER(SamplerState, SeparateTranslucencySampler)
    SHADER_PARAMETER(FVector4f, SeparateTranslucencyUvScaleBias)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FFFXSceneRestoreParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_STRUCT_INCLUDE(FFFXMirroredSceneParameters, Mirrored)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepth)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Upscaled)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, Shown)
    SHADER_PARAMETER(FIntPoint, UpscaledRectMin)
    SHADER_PARAMETER(FVector2f, OutputInvSize)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FFFXResolveDepthParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, SceneDepth)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXDrawnDepth)
    SHADER_PARAMETER(FVector3f, FFXDepthMapping)
    SHADER_PARAMETER(FVector2f, OutputInvSize)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class FFFXFindShownPS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXFindShownPS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXFindShownPS, FGlobalShader);
    using FParameters = FFFXFindShownParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

class FFFXResolveDepthPS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXResolveDepthPS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXResolveDepthPS, FGlobalShader);
    using FParameters = FFFXResolveDepthParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

class FFFXSceneRestorePS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXSceneRestorePS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXSceneRestorePS, FGlobalShader);
    using FParameters = FFFXSceneRestoreParameters;

    class FWritesDepth : SHADER_PERMUTATION_BOOL("WRITES_DEPTH");
    using FPermutationDomain = TShaderPermutationDomain<FWritesDepth>;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
