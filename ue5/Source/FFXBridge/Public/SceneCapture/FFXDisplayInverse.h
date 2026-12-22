#pragma once

#include "CoreMinimal.h"
#include "FFXDisplayInverseShaders.h"
#include "HAL/CriticalSection.h"
#include "SceneViewExtension.h"
#include "UObject/StrongObjectPtr.h"
#include <atomic>

class FTextureResource;
class UMaterialInstanceDynamic;
class UTextureRenderTargetVolume;

// Bot: What a shader needs to turn an FFX display colour into the scene light UE5 shows as it (FFXDisplayInverse.ush).
struct FFXDisplayInverseInputs
{
    FTextureResource* Inverse           = nullptr;
    float             VignetteIntensity = 0.0f;
    FVector2f         VignetteCentre    = FVector2f(0.5f, 0.5f);
    FLinearColor      VignetteColour    = FLinearColor::Black;
    FLinearColor      SceneColourTint   = FLinearColor::White;
};

// Bot: Turns FFX's display-ready colours back into the scene light UE5's post processing shows as them, so FFX's pixels
// come out of UE5's grading and tone curve as FFX drew them. Whenever the view's resolved post process settings change
// it rebuilds a volume texture from display colour to the LUT-encoded scene colour the tonemapper shows as it; the scene
// quads look FFX's colours up in it, and divide out the per-pixel terms the tonemapper multiplies in around its LUT.
class FFXBRIDGE_API FFXDisplayInverse : public FWorldSceneViewExtension
{
public:
    FFXDisplayInverse(const FAutoRegister& AutoRegister, UWorld* InWorld);

    // Bot: Sets the material's inverse inputs; false until the view's colour path is one it has inverted.
    bool ApplyTo(UMaterialInstanceDynamic& Material) const;

    // Bot: The same inputs for a global shader; no Inverse while ApplyTo would fail.
    FFXDisplayInverseInputs GetInputs() const;

    virtual void SetupViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void SetupView(FSceneViewFamily& InViewFamily, FSceneView& InView) override;
    virtual void BeginRenderViewFamily(FSceneViewFamily& InViewFamily) override {}
    virtual void PreRenderView_RenderThread(FRDGBuilder& GraphBuilder, FSceneView& InView) override;

private:
    struct FColourPath
    {
        FFFXColourGradingParameters Grading;
        uint32 EngineLUTSize   = 0;
        float  EngineLUTLevels = 0.0f;
        float  LUTMax          = 0.0f;
        uint32 Key             = 0;
    };

    static FString UnsupportedReason(const FSceneViewFamily& Family, const FSceneView& View);
    static FColourPath ReadColourPath(const FSceneViewFamily& Family, const FSceneView& View);
    static FFXDisplayInverseInputs ReadLensTerms(const FSceneView& View);

    void EnsureTexture();

    TStrongObjectPtr<UTextureRenderTargetVolume> Texture;
    FTextureResource* TextureResource = nullptr;

    FFXDisplayInverseInputs Lens;
    bool       bHasColourPath = false;
    FString    WarnedReason;

    // Bot: Written on the game thread, built from on the render thread.
    FCriticalSection         Lock;
    TOptional<FColourPath>   PendingPath;

    uint32            BuiltKey = 0;
    std::atomic<bool> bBuilt   = false;
};
