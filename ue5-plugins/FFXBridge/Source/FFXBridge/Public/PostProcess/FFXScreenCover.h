#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"

#include <atomic>

// Bot: The flat colour FFX paints over the screen while a transition runs - opaque black behind the
// battle shatter, fading out as the battle comes up. Drawn into the scene rather than returned, so it
// lands under the draws that follow it.
class FFXBRIDGE_API FFXScreenCover
{
public:
    void SetColour(const FLinearColor& InColour);

    bool IsActive() const { return ColourA.load(std::memory_order_relaxed) > 0.0f; }

    void Draw_RenderThread(
        FRDGBuilder& GraphBuilder, const FSceneView& View, const FScreenPassRenderTarget& Output);

private:
    std::atomic<float> ColourR { 0.0f };
    std::atomic<float> ColourG { 0.0f };
    std::atomic<float> ColourB { 0.0f };
    std::atomic<float> ColourA { 0.0f };
};
