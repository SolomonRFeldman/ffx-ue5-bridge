#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "ShaderParameterStruct.h"

// Bot: FFX's held-frame blends (Blendframe, Blur's trail), laying a held frame over the frame being composed. Declared in this module because shader
// types must register before the shader system starts.

BEGIN_SHADER_PARAMETER_STRUCT(FFFXBlendFrameParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXHeldFrame)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXHeldFrameSampler)
    SHADER_PARAMETER(FVector4f, FFXColour)
    SHADER_PARAMETER(float, FFXSteps)
    SHADER_PARAMETER(FVector4f, FFXUvScaleBias)
    SHADER_PARAMETER(float, FFXAlphaFloor)
    SHADER_PARAMETER(FVector4f, FFXViewToTexture)
    SHADER_PARAMETER(FVector4f, FFXViewRect)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class FFFXBlendFramePS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXBlendFramePS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXBlendFramePS, FGlobalShader);
    using FParameters = FFFXBlendFrameParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
