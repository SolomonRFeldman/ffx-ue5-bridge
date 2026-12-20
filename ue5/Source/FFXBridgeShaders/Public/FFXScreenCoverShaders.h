#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "ShaderParameterStruct.h"

// Bot: The flat cover FFX paints the screen out with. Declared in this module because shader types
// must register before the shader system starts.

BEGIN_SHADER_PARAMETER_STRUCT(FFFXScreenCoverParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER(FVector4f, FFXCoverColour)
    RENDER_TARGET_BINDING_SLOTS()
END_SHADER_PARAMETER_STRUCT()

class FFFXScreenCoverPS : public FGlobalShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXScreenCoverPS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXScreenCoverPS, FGlobalShader);
    using FParameters = FFFXScreenCoverParameters;

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }
};
