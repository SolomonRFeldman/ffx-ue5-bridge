#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "ShaderParameterStruct.h"

// Bot: The CrossFade filter's shader. Declared in this module because shader types must register
// before the shader system starts.

BEGIN_SHADER_PARAMETER_STRUCT(FFFXCrossFadeParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER(float, FFXFrozenOpacity)
    SHADER_PARAMETER(FVector2f, FFXColourInvSize)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXLiveColour)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXFrozenColour)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXBlendSampler)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class FFFXCrossFadePS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXCrossFadePS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXCrossFadePS, FGlobalShader);
    using FParameters = FFFXCrossFadeParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
