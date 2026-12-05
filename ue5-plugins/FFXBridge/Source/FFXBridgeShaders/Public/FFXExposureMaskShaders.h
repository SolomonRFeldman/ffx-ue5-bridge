#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "SceneView.h"
#include "ShaderParameterStruct.h"

// Bot: The global shader that writes the mirror layer's auto-exposure metering mask. Declared in
// this module because shader types must register before the shader system starts.

BEGIN_SHADER_PARAMETER_STRUCT(FFFXExposureMaskParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER(FVector2f, FFXMaskInvSize)
    SHADER_PARAMETER(float, FFXDepthMappingA)
    SHADER_PARAMETER(float, FFXDepthMappingB)
    SHADER_PARAMETER(float, FFXDistanceScale)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXMirrorDepth)
    SHADER_PARAMETER_TEXTURE(Texture2D, FFXSurfaceDepth)
    SHADER_PARAMETER_SAMPLER(SamplerState, FFXMirrorDepthSampler)
    SHADER_PARAMETER_RDG_TEXTURE(Texture2D, FFXSceneDepth)
    SHADER_PARAMETER_STRUCT_REF(FViewUniformShaderParameters, View)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class FFFXExposureMaskPS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXExposureMaskPS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXExposureMaskPS, FGlobalShader);
    using FParameters = FFFXExposureMaskParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
