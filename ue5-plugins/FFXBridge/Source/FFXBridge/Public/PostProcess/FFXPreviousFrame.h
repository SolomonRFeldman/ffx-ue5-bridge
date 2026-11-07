#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"

// Bot: Each view's finished frame, kept for the frame after. FFX's distortion reads a copy of its frame
// taken after the last frame's effects - its own distortion included - so it bends a picture that
// already holds them. Render thread only.
class FFXBRIDGE_API FFXPreviousFrame
{
public:
    FFXPreviousFrame() = default;
    UE_NONCOPYABLE(FFXPreviousFrame);

    void ForgetStale_RenderThread(uint32 FrameNumber);

    // Bot: Null unless this view kept its frame on the frame just before, at this size.
    FRDGTextureRef Resolve_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View, FIntPoint Size) const;

    void Keep_RenderThread(FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassTexture& Finished);

private:
    struct FKeptFrame
    {
        TRefCountPtr<IPooledRenderTarget> Texture;
        uint32    FrameNumber = 0;
        FIntPoint Size        = FIntPoint::ZeroValue;
    };

    // Bot: Boxed so the extraction's write target survives the map growing.
    TMap<uint32, TUniquePtr<FKeptFrame>> KeptFrames;
};
