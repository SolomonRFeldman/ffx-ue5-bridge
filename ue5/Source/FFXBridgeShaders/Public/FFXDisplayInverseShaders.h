#pragma once

#include "CoreMinimal.h"
#include "GlobalShader.h"
#include "RenderGraphResources.h"
#include "SceneManagement.h"
#include "ShaderParameterStruct.h"

// Bot: The compute shader that builds the display inverse. Its post process names are the globals the engine's
// PostProcessCombineLUTs.usf reads on the filmic sRGB path, which the shader includes as its forward map.
BEGIN_SHADER_PARAMETER_STRUCT(FFFXColourGradingParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_STRUCT_REF(FWorkingColorSpaceShaderParameters, WorkingColorSpace)
    SHADER_PARAMETER(FVector3f, ColorScale)
    SHADER_PARAMETER(FVector4f, OverlayColor)
    SHADER_PARAMETER(FVector4f, ColorSaturation)
    SHADER_PARAMETER(FVector4f, ColorContrast)
    SHADER_PARAMETER(FVector4f, ColorGamma)
    SHADER_PARAMETER(FVector4f, ColorGain)
    SHADER_PARAMETER(FVector4f, ColorOffset)
    SHADER_PARAMETER(FVector4f, ColorSaturationShadows)
    SHADER_PARAMETER(FVector4f, ColorContrastShadows)
    SHADER_PARAMETER(FVector4f, ColorGammaShadows)
    SHADER_PARAMETER(FVector4f, ColorGainShadows)
    SHADER_PARAMETER(FVector4f, ColorOffsetShadows)
    SHADER_PARAMETER(FVector4f, ColorSaturationMidtones)
    SHADER_PARAMETER(FVector4f, ColorContrastMidtones)
    SHADER_PARAMETER(FVector4f, ColorGammaMidtones)
    SHADER_PARAMETER(FVector4f, ColorGainMidtones)
    SHADER_PARAMETER(FVector4f, ColorOffsetMidtones)
    SHADER_PARAMETER(FVector4f, ColorSaturationHighlights)
    SHADER_PARAMETER(FVector4f, ColorContrastHighlights)
    SHADER_PARAMETER(FVector4f, ColorGammaHighlights)
    SHADER_PARAMETER(FVector4f, ColorGainHighlights)
    SHADER_PARAMETER(FVector4f, ColorOffsetHighlights)
    SHADER_PARAMETER(float, ColorCorrectionShadowsMax)
    SHADER_PARAMETER(float, ColorCorrectionHighlightsMin)
    SHADER_PARAMETER(float, ColorCorrectionHighlightsMax)
    SHADER_PARAMETER(float, WhiteTemp)
    SHADER_PARAMETER(float, WhiteTint)
    SHADER_PARAMETER(uint32, bIsTemperatureWhiteBalance)
    SHADER_PARAMETER(float, BlueCorrection)
    SHADER_PARAMETER(float, ExpandGamut)
    SHADER_PARAMETER(float, ToneCurveAmount)
    SHADER_PARAMETER(float, FilmSlope)
    SHADER_PARAMETER(float, FilmToe)
    SHADER_PARAMETER(float, FilmShoulder)
    SHADER_PARAMETER(float, FilmBlackClip)
    SHADER_PARAMETER(float, FilmWhiteClip)
    SHADER_PARAMETER(FVector3f, MappingPolynomial)
    SHADER_PARAMETER(FVector3f, InverseGamma)
    SHADER_PARAMETER(uint32, OutputGamut)
    SHADER_PARAMETER(uint32, TonemappingSDRInvEOTF)
    SHADER_PARAMETER(uint32, LUTShaper)
    SHADER_PARAMETER(float, LUTInvMax)
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FFFXEngineLUTParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_STRUCT_INCLUDE(FFFXColourGradingParameters, Grading)
    SHADER_PARAMETER(uint32, EngineLUTSize)
    SHADER_PARAMETER(float, EngineLUTLevels)
    SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture3D<float4>, RWEngineLUT)
END_SHADER_PARAMETER_STRUCT()

BEGIN_SHADER_PARAMETER_STRUCT(FFFXDisplayInverseParameters, FFXBRIDGESHADERS_API)
    SHADER_PARAMETER_RDG_TEXTURE(Texture3D<float4>, EngineLUT)
    SHADER_PARAMETER(float, LUTMax)
    SHADER_PARAMETER(uint32, InverseSize)
    SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture3D<float4>, RWDisplayInverse)
END_SHADER_PARAMETER_STRUCT()

// Bot: Both passes compile FFXDisplayInverse.usf, which includes the engine's filmic sRGB LUT code.
class FFFXDisplayInverseShader : public FGlobalShader
{
public:
    static constexpr uint32 GroupSize = 4;

    FFFXDisplayInverseShader() = default;
    FFFXDisplayInverseShader(const FGlobalShaderType::CompiledShaderInitializerType& Initializer) : FGlobalShader(Initializer) {}

    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Parameters)
    {
        return IsFeatureLevelSupported(Parameters.Platform, ERHIFeatureLevel::SM5);
    }

    static void ModifyCompilationEnvironment(
        const FGlobalShaderPermutationParameters& Parameters, FShaderCompilerEnvironment& OutEnvironment)
    {
        FGlobalShader::ModifyCompilationEnvironment(Parameters, OutEnvironment);
        OutEnvironment.SetDefine(TEXT("THREADGROUP_SIZE"), GroupSize);
        OutEnvironment.SetDefine(TEXT("BLENDCOUNT"), 1);
        OutEnvironment.SetDefine(TEXT("TONEMAPPING_METHOD"), 0);
        OutEnvironment.SetDefine(TEXT("OUTPUT_DEVICE_SRGB"), 1);
        OutEnvironment.SetDefine(TEXT("USE_ACES_2"), 0);
    }
};

class FFFXEngineLUTCS : public FFFXDisplayInverseShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXEngineLUTCS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXEngineLUTCS, FFFXDisplayInverseShader);
    using FParameters = FFFXEngineLUTParameters;
};

class FFFXDisplayInverseCS : public FFFXDisplayInverseShader
{
public:
    DECLARE_EXPORTED_GLOBAL_SHADER(FFFXDisplayInverseCS, FFXBRIDGESHADERS_API);
    SHADER_USE_PARAMETER_STRUCT(FFFXDisplayInverseCS, FFFXDisplayInverseShader);
    using FParameters = FFFXDisplayInverseParameters;
};
