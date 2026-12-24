#pragma once

#include "CoreMinimal.h"
#include "Compositor/FFXShownScene.h"
#include "RenderGraphResources.h"
#include "SceneCapture/FFXDisplayInverse.h"
#include "FFXSceneRestoreShaders.h"
#include "ScreenPass.h"

class FSceneView;
struct FPostProcessMaterialInputs;

// Bot: Render thread. Puts FFX's own full resolution pixels back into UE5's upscaled scene wherever UE5 shows FFX's
// mirrored scene, under what UE5 laid over it. The mirror's quads still give FFX's scene its depth in UE5's world; this
// spares its picture the render resolution and the upscaler. Each view goes through the calls in order.
class FFXBRIDGE_API FFXSceneRestore
{
public:
    // Bot: DepthMapping is FFXStreamCamera's, of the FFX frame Scene is; InverseInputs is the mirror quads'.
    void BeginFrame(const FFXMirroredScene& InScene, const FVector2f& InDepthMapping, const FFXDisplayInverseInputs& InInverseInputs);

    void AfterBasePass(FRDGBuilder& GraphBuilder, const FSceneView& View);
    void BeforeUpscale(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);

    // Bot: The scene with FFX's pixels in it; invalid when there are none to put back.
    FScreenPassTexture AfterUpscale(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs, bool bWithDepth);

    // Bot: The scene's device depth, a texel per pixel of Output's rect, for FFX's effects to test against. FFX's own depth
    // counts only in a view from its camera.
    FRDGTextureRef TakeDepth(
        FRDGBuilder& GraphBuilder, const FSceneView& View, FRDGTextureRef SceneDepth, const FScreenPassRenderTarget& Output,
        bool bFromFFXCamera);

private:
    bool CanRestore() const;
    FFFXMirroredSceneParameters MirroredSceneParameters(const FSceneView& View) const;
    FRHITexture* TextureOf(EFFXSceneTexture Kind) const;
    FRHITexture* DrawnDepth() const;
    FVector3f DepthMappingParameter() const;

    FFXMirroredScene Scene;
    FVector2f DepthMapping = FVector2f::ZeroVector;
    FFXDisplayInverseInputs InverseInputs;

    // Bot: The view's own, from its base pass on. The exposure is the one the mirror's quads were drawn with.
    FRDGBufferSRVRef Exposure = nullptr;
    FRDGTextureRef Shown = nullptr;
    FRDGTextureRef Depth = nullptr;
};
