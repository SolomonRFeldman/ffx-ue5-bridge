#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "ShaderParameterStruct.h"

// Bot: Lays one mirrored FFX layer over the frame being composed. Declared in this module because shader types must
// register before the shader system starts.

BEGIN_SHADER_PARAMETER_STRUCT(FFFXLayerCompositeParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXLayerTexture)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXLayerSampler)
    SHADER_PARAMETER(FVector4f, FFXOutputRectMinAndInvSize)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class FFFXLayerCompositePS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXLayerCompositePS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXLayerCompositePS, FGlobalShader);
    using FParameters = FFFXLayerCompositeParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
