#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "SceneView.h"
#include "ShaderParameterStruct.h"

// Bot: The global shaders that draw FFX's effects, running our own shading (Shaders/FFXEffect.ush).
// Declared in their own PostConfigInit module because shader types must register before the shader
// system starts; the pass that uses them lives in FFXBridge.

BEGIN_SHADER_PARAMETER_STRUCT(FFFXEffectParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER(FMatrix44f, FFXViewProjection)
    SHADER_PARAMETER(FVector3f, FFXPreViewTranslation)
    // Bot: Which of FFX's shading models this batch runs, from the pixel shader's own hash.
    SHADER_PARAMETER(uint32, FFXEffectVariant)
    SHADER_PARAMETER(float, FFXSoftParticleScale)
    SHADER_PARAMETER(float, FFXSoftParticleContrast)
    SHADER_PARAMETER(float, FFXSoftParticleEnabled)
    SHADER_PARAMETER(float, FFXDepthUnitScale)
    SHADER_PARAMETER(FVector4f, FFXInvDeviceZToWorldZ)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXEffectTexture)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXEffectSampler)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXSceneDepth)
    SHADER_PARAMETER(float, FFXApplyPreExposure)
    SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

// Bot: No API macro on the class itself: DECLARE_EXPORTED_GLOBAL_SHADER already exports the members it
// generates, and doing both is an error (C2487).
class FFFXEffectVS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXEffectVS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXEffectVS, FGlobalShader);
    using FParameters = FFFXEffectParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

class FFFXEffectPS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXEffectPS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXEffectPS, FGlobalShader);
    using FParameters = FFFXEffectParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

// Bot: The backdrop layers' shader pair; no effect shading model applies to a finished painting.
BEGIN_SHADER_PARAMETER_STRUCT(FFFXBackdropParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER(FVector2f, FFXBackdropDepthMapping)
    SHADER_PARAMETER(float, FFXBackdropDistanceScale)
    SHADER_PARAMETER(FVector2f, FFXBackdropDeviceZ)
    SHADER_PARAMETER(float, FFXBackdropAlphaThreshold)
    SHADER_PARAMETER(float, FFXBackdropIsShadow)
    SHADER_PARAMETER(FVector4f, FFXBackdropColour)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXBackdropTexture)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXBackdropSampler)
    SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
END_SHADER_PARAMETER_STRUCT()

class FFFXBackdropVS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXBackdropVS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXBackdropVS, FGlobalShader);
    using FParameters = FFFXBackdropParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};

class FFFXBackdropPS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXBackdropPS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXBackdropPS, FGlobalShader);
    using FParameters = FFFXBackdropParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
