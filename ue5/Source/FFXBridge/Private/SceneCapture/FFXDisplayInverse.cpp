#include "SceneCapture/FFXDisplayInverse.h"

#include "Engine/TextureRenderTargetVolume.h"
#include "GlobalShader.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PixelFormat.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "SceneView.h"
#include "UnrealClient.h"

namespace
{
    constexpr int32 InverseSize = 64;

    // Bot: The tonemapper scales its LUT back up by this on the filmic SDR path (GetTonemappingMax).
    constexpr float FilmicLUTMax = 1.05f;

    int32 ConsoleInt(const TCHAR* Name)
    {
        const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
        return Variable ? Variable->GetInt() : 0;
    }

    float ConsoleFloat(const TCHAR* Name, float Default)
    {
        const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
        return Variable ? Variable->GetFloat() : Default;
    }

    // Bot: r.Color.Min, Mid and Max as the shader takes them: the parabola through (0, Min), (0.5, Mid) and (1, Max),
    // by its square, linear and constant terms.
    FVector3f MappingPolynomial()
    {
        const auto Level = [](const TCHAR* Name, float Default) { return FMath::Clamp(ConsoleFloat(Name, Default), -10.0f, 10.0f); };
        const float AtZero = Level(TEXT("r.Color.Min"), 0.0f);
        const float AtHalf = Level(TEXT("r.Color.Mid"), 0.5f);
        const float AtOne  = Level(TEXT("r.Color.Max"), 1.0f);
        const float Square = 2.0f * (AtZero + AtOne - 2.0f * AtHalf);
        return FVector3f(Square, AtOne - AtZero - Square, AtZero);
    }

    bool GradesColour(const FSceneViewFamily& Family)
    {
        return Family.EngineShowFlags.ColorGrading && ConsoleInt(TEXT("r.Color.Grading")) != 0;
    }

    const FPostProcessSettings& GradingSettings(const FSceneViewFamily& Family, const FSceneView& View)
    {
        return GradesColour(Family) ? View.FinalPostProcessSettings : FPostProcessSettings::GetDefault();
    }

    // Bot: As the engine's GetTonemappingMethod picks it: the console's, else the view's, else the project's.
    ETonemappingMethod TonemappingMethod(const FSceneView& View)
    {
        const int32 Override = ConsoleInt(TEXT("r.LUT.TonemappingMethod"));
        const ETonemappingMethod OfView = View.FinalPostProcessSettings.TonemappingMethod;
        const ETonemappingMethod Method = Override >= 0 ? static_cast<ETonemappingMethod>(Override)
            : OfView != ETonemappingMethod::Default ? OfView
            : static_cast<ETonemappingMethod>(ConsoleInt(TEXT("r.DefaultFeature.TonemappingMethod")));
        return Method == ETonemappingMethod::StandardACES ? Method : ETonemappingMethod::Filmic;
    }
}

FFXDisplayInverse::FFXDisplayInverse(const FAutoRegister& AutoRegister, UWorld* InWorld)
    : FWorldSceneViewExtension(AutoRegister, InWorld)
{
}

bool FFXDisplayInverse::ApplyTo(UMaterialInstanceDynamic& Material) const
{
    if (!bHasColourPath || !bBuilt) return false;

    Material.SetTextureParameterValue(TEXT("DisplayInverse"), Texture.Get());
    Material.SetScalarParameterValue(TEXT("VignetteIntensity"), Lens.VignetteIntensity);
    Material.SetVectorParameterValue(TEXT("VignetteCentre"),
        FLinearColor(Lens.VignetteCentre.X, Lens.VignetteCentre.Y, 0.0f, 0.0f));
    Material.SetVectorParameterValue(TEXT("VignetteColour"), Lens.VignetteColour);
    Material.SetVectorParameterValue(TEXT("SceneColourTint"), Lens.SceneColourTint);
    return true;
}

FFXDisplayInverseInputs FFXDisplayInverse::GetInputs() const
{
    FFXDisplayInverseInputs Inputs = Lens;
    Inputs.Inverse = bHasColourPath && bBuilt ? TextureResource : nullptr;
    return Inputs;
}

FString FFXDisplayInverse::UnsupportedReason(const FSceneViewFamily& Family, const FSceneView& View)
{
    if (!Family.EngineShowFlags.Tonemapper) return TEXT("the tonemapper is off");
    if (TonemappingMethod(View) != ETonemappingMethod::Filmic) return TEXT("the tonemapping method isn't Filmic");
    if (Family.RenderTarget->GetDisplayOutputFormat() != EDisplayOutputFormat::SDR_sRGB) return TEXT("the output isn't SDR sRGB");
    if (ConsoleFloat(TEXT("r.TonemapperGamma"), 0.0f) > 0.0f) return TEXT("r.TonemapperGamma replaces the sRGB curve");
    if (ConsoleInt(TEXT("r.LUT.Shaper")) != 0) return TEXT("r.LUT.Shaper isn't the log shaper");
    if (View.FinalPostProcessSettings.VignetteType != EVignetteType::CosineFourthLaw) return TEXT("the vignette isn't the cosine fourth law one");

    if (GradesColour(Family))
    {
        for (const FFinalPostProcessSettings::FLUTBlenderEntry& Entry : View.FinalPostProcessSettings.ContributingLUTs)
        {
            if (Entry.LUTTexture && Entry.Weight > 0.0f) return TEXT("a colour grading LUT texture is blended in");
        }
    }
    return FString();
}

FFXDisplayInverse::FColourPath FFXDisplayInverse::ReadColourPath(const FSceneViewFamily& Family, const FSceneView& View)
{
    const FPostProcessSettings& Settings = GradingSettings(Family, View);

    // Bot: Zeroed whole, padding included, so the key below is a function of the values alone.
    FColourPath Path;
    FMemory::Memzero(&Path, sizeof(Path));

    FFFXColourGradingParameters& Grading = Path.Grading;

    // Bot: The view's ColorScale and OverlayColor are camera fades; FFX's pixels fade with UE5's, so they're left out.
    Grading.ColorScale   = FVector3f(1.0f);
    Grading.OverlayColor = FVector4f(0.0f, 0.0f, 0.0f, 0.0f);

    Grading.ColorSaturation = FVector4f(Settings.ColorSaturation);
    Grading.ColorContrast   = FVector4f(Settings.ColorContrast);
    Grading.ColorGamma      = FVector4f(Settings.ColorGamma);
    Grading.ColorGain       = FVector4f(Settings.ColorGain);
    Grading.ColorOffset     = FVector4f(Settings.ColorOffset);

    Grading.ColorSaturationShadows = FVector4f(Settings.ColorSaturationShadows);
    Grading.ColorContrastShadows   = FVector4f(Settings.ColorContrastShadows);
    Grading.ColorGammaShadows      = FVector4f(Settings.ColorGammaShadows);
    Grading.ColorGainShadows       = FVector4f(Settings.ColorGainShadows);
    Grading.ColorOffsetShadows     = FVector4f(Settings.ColorOffsetShadows);

    Grading.ColorSaturationMidtones = FVector4f(Settings.ColorSaturationMidtones);
    Grading.ColorContrastMidtones   = FVector4f(Settings.ColorContrastMidtones);
    Grading.ColorGammaMidtones      = FVector4f(Settings.ColorGammaMidtones);
    Grading.ColorGainMidtones       = FVector4f(Settings.ColorGainMidtones);
    Grading.ColorOffsetMidtones     = FVector4f(Settings.ColorOffsetMidtones);

    Grading.ColorSaturationHighlights = FVector4f(Settings.ColorSaturationHighlights);
    Grading.ColorContrastHighlights   = FVector4f(Settings.ColorContrastHighlights);
    Grading.ColorGammaHighlights      = FVector4f(Settings.ColorGammaHighlights);
    Grading.ColorGainHighlights       = FVector4f(Settings.ColorGainHighlights);
    Grading.ColorOffsetHighlights     = FVector4f(Settings.ColorOffsetHighlights);

    Grading.ColorCorrectionShadowsMax    = Settings.ColorCorrectionShadowsMax;
    Grading.ColorCorrectionHighlightsMin = Settings.ColorCorrectionHighlightsMin;
    Grading.ColorCorrectionHighlightsMax = Settings.ColorCorrectionHighlightsMax;

    Grading.WhiteTemp                  = Settings.WhiteTemp;
    Grading.WhiteTint                  = Settings.WhiteTint;
    Grading.bIsTemperatureWhiteBalance = Settings.TemperatureType == ETemperatureMethod::TEMP_WhiteBalance;

    Grading.BlueCorrection  = Settings.BlueCorrection;
    Grading.ExpandGamut     = Settings.ExpandGamut;
    Grading.ToneCurveAmount = Settings.ToneCurveAmount;
    Grading.FilmSlope       = Settings.FilmSlope;
    Grading.FilmToe         = Settings.FilmToe;
    Grading.FilmShoulder    = Settings.FilmShoulder;
    Grading.FilmBlackClip   = Settings.FilmBlackClip;
    Grading.FilmWhiteClip   = Settings.FilmWhiteClip;

    Grading.MappingPolynomial = MappingPolynomial();

    const float DisplayGamma = Family.RenderTarget->GetDisplayGamma();
    Grading.InverseGamma = FVector3f(1.0f / DisplayGamma, 2.2f / DisplayGamma, 1.0f);
    Grading.OutputGamut  = static_cast<uint32>(Family.RenderTarget->GetDisplayColorGamut());

    const int32 SDRInvEOTF = ConsoleInt(TEXT("r.LUT.TonemappingSDRInvEOTF"));
    Grading.TonemappingSDRInvEOTF = SDRInvEOTF >= 0
        ? static_cast<uint32>(SDRInvEOTF)
        : static_cast<uint32>(TonemappingMethod(View) == ETonemappingMethod::StandardACES);

    Grading.LUTShaper = 0;
    Grading.LUTInvMax = 1.0f / FilmicLUTMax;

    Path.EngineLUTSize = static_cast<uint32>(ConsoleInt(TEXT("r.LUT.Size")));
    Path.LUTMax        = FilmicLUTMax;

    // Bot: FSceneViewState::CreateLUTRenderTarget's format for an SDR view: 10-bit where it takes UAV writes, else 8-bit.
    Path.EngineLUTLevels = UE::PixelFormat::HasCapabilities(PF_A2B10G10R10, EPixelFormatCapabilities::UAV) ? 1023.0f : 255.0f;

    Path.Key = FCrc::MemCrc32(&Path, STRUCT_OFFSET(FColourPath, Key));
    return Path;
}

FFXDisplayInverseInputs FFXDisplayInverse::ReadLensTerms(const FSceneView& View)
{
    const FPostProcessSettings& Settings = View.FinalPostProcessSettings;

    FFXDisplayInverseInputs Terms;
    Terms.VignetteIntensity = Settings.VignetteIntensity;
    Terms.VignetteCentre    = Settings.VignetteCenter;
    Terms.VignetteColour    = Settings.VignetteColor;
    Terms.SceneColourTint   = Settings.SceneColorTint;
    return Terms;
}

void FFXDisplayInverse::EnsureTexture()
{
    if (Texture) return;

    UTextureRenderTargetVolume* Target = NewObject<UTextureRenderTargetVolume>();
    Target->bSupportsUAV = true;
    Target->Init(InverseSize, InverseSize, InverseSize, PF_FloatRGBA);

    Texture.Reset(Target);
    TextureResource = Target->GetResource();
}

void FFXDisplayInverse::SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView)
{
    if (InView.bIsSceneCapture || InView.bIsReflectionCapture || InViewFamily.SceneCaptureSource != SCS_FinalColorLDR)
    {
        return;
    }

    const FString Reason = UnsupportedReason(InViewFamily, InView);
    bHasColourPath = Reason.IsEmpty();
    if (!bHasColourPath)
    {
        if (Reason != WarnedReason)
        {
            WarnedReason = Reason;
            UE_LOG(LogTemp, Warning,
                TEXT("FFXBridge: [display-inverse] can't invert this view's colours: %s. FFX's scene is hidden."), *Reason);
        }
        return;
    }
    WarnedReason.Reset();

    EnsureTexture();
    Lens = ReadLensTerms(InView);

    FColourPath Path = ReadColourPath(InViewFamily, InView);
    FScopeLock ScopeLock(&Lock);
    PendingPath = MoveTemp(Path);
}

void FFXDisplayInverse::PreRenderView_RenderThread(FRDGBuilder& GraphBuilder, FSceneView& InView)
{
    if (InView.bIsSceneCapture || InView.bIsReflectionCapture || !TextureResource) return;

    TOptional<FColourPath> Path;
    {
        FScopeLock ScopeLock(&Lock);
        Path = PendingPath;
    }
    if (!Path || (bBuilt && Path->Key == BuiltKey)) return;

    const FTextureRHIRef TargetRHI = TextureResource->GetTextureRHI();
    if (!TargetRHI.IsValid()) return;

    FRDGTextureRef Target = RegisterExternalTexture(GraphBuilder, TargetRHI, TEXT("FFXDisplayInverse"));
    FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(InView.GetFeatureLevel());

    const int32 EngineLUTSize = static_cast<int32>(Path->EngineLUTSize);
    FRDGTextureRef EngineLUT = GraphBuilder.CreateTexture(
        FRDGTextureDesc::Create3D(FIntVector(EngineLUTSize), PF_FloatRGBA, FClearValueBinding::None,
                                  TexCreate_ShaderResource | TexCreate_UAV),
        TEXT("FFXDisplayInverse.EngineLUT"));

    FFFXEngineLUTCS::FParameters* LUTParameters = GraphBuilder.AllocParameters<FFFXEngineLUTCS::FParameters>();
    LUTParameters->Grading                   = Path->Grading;
    LUTParameters->Grading.WorkingColorSpace = GDefaultWorkingColorSpaceUniformBuffer.GetUniformBufferRef();
    LUTParameters->EngineLUTSize             = Path->EngineLUTSize;
    LUTParameters->EngineLUTLevels           = Path->EngineLUTLevels;
    LUTParameters->RWEngineLUT               = GraphBuilder.CreateUAV(EngineLUT);

    FComputeShaderUtils::AddPass(
        GraphBuilder, RDG_EVENT_NAME("FFXDisplayInverse.EngineLUT"), TShaderMapRef<FFFXEngineLUTCS>(ShaderMap), LUTParameters,
        FComputeShaderUtils::GetGroupCount(FIntVector(EngineLUTSize), FFFXEngineLUTCS::GroupSize));

    FFFXDisplayInverseCS::FParameters* Parameters = GraphBuilder.AllocParameters<FFFXDisplayInverseCS::FParameters>();
    Parameters->EngineLUT        = EngineLUT;
    Parameters->LUTMax           = Path->LUTMax;
    Parameters->InverseSize      = InverseSize;
    Parameters->RWDisplayInverse = GraphBuilder.CreateUAV(Target);

    FComputeShaderUtils::AddPass(
        GraphBuilder, RDG_EVENT_NAME("FFXDisplayInverse.Solve"), TShaderMapRef<FFFXDisplayInverseCS>(ShaderMap), Parameters,
        FComputeShaderUtils::GetGroupCount(FIntVector(InverseSize), FFFXDisplayInverseCS::GroupSize));

    GraphBuilder.SetTextureAccessFinal(Target, ERHIAccess::SRVMask);

    BuiltKey = Path->Key;
    bBuilt   = true;
}
