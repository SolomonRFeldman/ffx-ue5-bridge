#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"

#include <atomic>

// Bot: One snapshot of the composited scene, held across frames. FFX freezes the screen once and
// several filters then draw against that one copy - the crossfade over it, the battle-transition
// shards through it - so the copy outlives any single filter.
class FFXBRIDGE_API FFXFrozenFrame
{
public:
    void SetHeld(bool bInHeld) { bHeld.store(bInHeld, std::memory_order_relaxed); }
    bool IsHeld() const { return bHeld.load(std::memory_order_relaxed); }

    FRDGTextureRef Resolve_RenderThread(FRDGBuilder& GraphBuilder, const FScreenPassTexture& Composited);

    // Bot: Only valid from the frame after the capture; the pooled target has no RHI texture until
    // the graph that copies into it has run.
    FRHITexture* GetRHITexture() const { return Frozen.IsValid() ? Frozen->GetRHI() : nullptr; }

private:
    std::atomic<bool> bHeld { false };

    TRefCountPtr<IPooledRenderTarget> Frozen;
};
