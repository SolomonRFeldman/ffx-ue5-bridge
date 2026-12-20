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
    // Bot: The frame's captured vertices, and the batch's first.
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXEffectVertices)
    SHADER_PARAMETER(uint32, FFXFirstVertex)
    SHADER_PARAMETER(FMatrix44f, FFXClipToViewClip)
    SHADER_PARAMETER(float, FFXScreenSpace)
    // Bot: Which of FFX's shading models this batch runs, from the pixel shader's own hash.
    SHADER_PARAMETER(uint32, FFXEffectVariant)
    SHADER_PARAMETER(float, FFXSoftParticleScale)
    SHADER_PARAMETER(float, FFXSoftParticleContrast)
    SHADER_PARAMETER(float, FFXSoftParticleEnabled)
    SHADER_PARAMETER(float, FFXDepthUnitScale)
    SHADER_PARAMETER(FVector4f, FFXInvDeviceZToWorldZ)
    SHADER_PARAMETER(float, FFXDepthTestEnabled)
    SHADER_PARAMETER(FVector4f, FFXTargetRectMinAndInvSize)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXEffectTexture)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXEffectSampler)
    // Bot: UE5's copy of the frame FFX held that a frame-copy batch samples.
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXHeldFrame)
    SHADER_PARAMETER(float, FFXSamplesHeldFrame)
    // Bot: The batch's own cb0 blocks: Clut's colBs, colSs, lv; SubtractTarget's UvScaleBias.
    SHADER_PARAMETER_ARRAY(FVector4f, FFXEffectConstants, [3])
    // Bot: The frame as it stood before any effect drew, for SubtractTarget's TargetTexture.
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXSceneBeforeEffects)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXSceneDepth)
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
