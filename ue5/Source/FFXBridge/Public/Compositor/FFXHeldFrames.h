#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"
#include "UiCapture/FFXFrameLayers.h"

// Bot: Render thread. The frames FFX holds across frames (rt+0x1232c, rt+0xa8, rt+0xac, Blur's accumulate buffer, the
// battle swirl's snapshot), as UE5's copies of its own frame. Over UE5's world each UE5 frame starts from the frames the last one left;
// over FFX's own pixels, which change only with FFX's frames, every drawing of an FFX frame starts from the frames as
// the previous FFX frame left them.
class FFXBRIDGE_API FFXHeldFrames
{
public:
    void Begin_RenderThread(uint32 FfxFrameId, bool bStepsEveryDrawing);
    void End_RenderThread(FRDGBuilder& GraphBuilder);

    void Hold_RenderThread(FRDGBuilder& GraphBuilder, EFFXHeldFrame Held, const FScreenPassTexture& Source);

    // Bot: A copy of the view's rect alone; invalid while FFX hasn't held a frame there.
    FScreenPassTexture Read_RenderThread(FRDGBuilder& GraphBuilder, EFFXHeldFrame Held);

private:
    struct FHeld
    {
        // Bot: As the last FFX frame left it.
        TRefCountPtr<IPooledRenderTarget> Committed;
        // Bot: As the latest drawing of the shown FFX frame left it; committed once UE5 moves on to the next.
        TRefCountPtr<IPooledRenderTarget> Pending;
        FRDGTextureRef Working = nullptr;
    };

    static constexpr int32 HeldCount = 5;

    FHeld* Find(EFFXHeldFrame Held);

    FHeld Frames[HeldCount];
    uint32 ShownFrameId = 0;
    bool bHaveShown = false;
};
