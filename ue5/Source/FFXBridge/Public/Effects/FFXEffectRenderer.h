#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"
#include "ScreenPass.h"
#include "Compositor/FFXFrameComposition.h"
#include "Effects/FFXEffectBlend.g.h"
#include "Effects/FFXEffectDraw.h"
#include "Effects/FFXEffectVariant.g.h"

class FSceneView;

// Bot: Render thread. Draws FFX's effects with our own shaders rather than through a UE5 material, whose blend
// modes cannot express FFX's subtractive blends and whose single shading model cannot serve the family's two. Blend
// state comes straight from the captured D3D11_BLEND_DESC. The vertices never leave the GPU: UE5's vertex shader reads
// them from the texture FFX's frame captured them into. The compositor asks for each layer's effects in FFX's order.
class FFXBRIDGE_API FFXEffectRenderer
{
public:
    // Bot: One contiguous run of triangles sharing a blend equation, a shading model and a texture.
    struct FBatch
    {
        int32           FirstVertex = 0;
        int32           VertexCount = 0;
        EFFXEffectBlend Blend       = EFFXEffectBlend::None;

        // Bot: Which of FFX's shading models to run, resolved from the draw's pixel-shader hash.
        EFFXEffectVariant Variant = EFFXEffectVariant::None;

        // Bot: Positions are already NDC - drawn with an identity transform rather than the view's.
        bool bScreenSpace = false;

        bool bIgnoresDepth = false;

        // Bot: Null until the shared texture resolves; the shader reads white in the meantime.
        FTextureRHIRef Texture;

        // Bot: Samples the battle swirl's snapshot rather than FFX artwork; skipped until one is held.
        bool bFrozenFrame = false;

        // Bot: Samples UE5's copy of the frame FFX held for it; Uv then addresses FFX's screen, and FFX's clip position
        // offsets it.
        EFFXHeldFrame FrameCopySource = EFFXHeldFrame::None;

        // Bot: Which run of its layer kind's draws this frame; drawn at the layer of the same run.
        uint8 LayerRun = 0;

        // Bot: FFXEffectFrameDraw::EntryOnBone.
        int32 EntryOnBone = INDEX_NONE;

        bool SamplesHeldFrame() const { return FrameCopySource != EFFXHeldFrame::None; }
        EFFXHeldFrame SampledHeldFrame() const { return bFrozenFrame ? EFFXHeldFrame::Snapshot : FrameCopySource; }

        float SoftParticleScale    = 0.0f;
        float SoftParticleContrast = 1.0f;
        bool  bSoftParticleEnabled = false;

        // Bot: The shading model's own cb0 blocks (FFXEffectDraw::EffectConstants).
        FLinearColor EffectConstants[FFXEffectDraw::EffectConstantBlocks] = {};
    };

    struct FFrameData
    {
        // Bot: The frame's captured vertices, in FFX's clip space; null when it has none.
        FTextureRHIRef           Vertices;
        // Bot: FFX's clip space to UE5's world; unset while FFX's camera isn't known, and then only screen-space batches show.
        TOptional<FMatrix>       FfxClipToWorld;

        TArray<FBatch>           Batches;

        // Bot: The battle swirl's glass: its own frame layer, drawn in the transition layer's slot, not the world.
        TArray<FBatch>           TransitionBatches;
        // Bot: FFX's distortions (FUN_006531b0), drawn in their own layer over the frame FFX held for them.
        TArray<FBatch>           DistortionBatches;
        // Bot: The effects of FFX's transparent pass (FUN_00650670), drawn in its layer's slot, after the copies FFX
        // makes of the frame before it.
        TArray<FBatch>           TransparentPassBatches;

        float DepthUnitScale = 0.0f;

        bool IsEmpty() const
        {
            return (Batches.IsEmpty() && TransitionBatches.IsEmpty() && DistortionBatches.IsEmpty()
                    && TransparentPassBatches.IsEmpty())
                || !Vertices.IsValid();
        }
    };

    // Bot: A frame FFX holds, as this FFX frame has it so far; null while FFX hasn't held one there.
    using FReadHeldFrame = TFunctionRef<FRDGTextureRef(EFFXHeldFrame)>;

    // Bot: Where a view's effects draw: over its frame, depth-tested against its scene depth.
    struct FTarget
    {
        const FSceneView& View;
        FRDGTextureRef SceneDepth;
        FScreenPassRenderTarget Output;
    };

    // Bot: Render thread, like everything here.
    void SetFrame(FFrameData&& Frame);
    // Bot: By a level effect's entry, how far to move its draws in UE5's world to keep them on the body shown.
    void SetShifts(TMap<int32, FMatrix>&& InShifts) { Shifts = MoveTemp(InShifts); }
    bool HasEffects() const { return !Data.IsEmpty(); }

    // Bot: Views that don't show FFX's frame hold none of its frames: the scene's and the transparent pass's effects
    // draw over UE5's world as they are, without the frame copies.
    void DrawOverWorld(FRDGBuilder& GraphBuilder, const FTarget& Target);

    // Bot: The scene's effects of runs with no Scene layer, under all of FFX's layers; a run's effects otherwise draw
    // over its Scene layer, UE5's world or a mirrored backdrop (title-like rooms).
    void DrawUnlayered(
        FRDGBuilder& GraphBuilder, const FTarget& Target, const FFXFrameComposition& Composition, FReadHeldFrame ReadHeld);

    // Bot: The effects FFX draws at this layer: a scene run's, the transparent pass's, the distortions' or the swirl's
    // glass.
    void DrawLayer(FRDGBuilder& GraphBuilder, const FTarget& Target, const FFXComposedLayer& Layer, FReadHeldFrame ReadHeld);

private:
    // Bot: Draws a layer's batches in order, each run of frame copies over UE5's copy of the frame it samples.
    void DrawLayerBatches(
        FRDGBuilder& GraphBuilder, const FTarget& Target, TConstArrayView<FBatch> Batches, FReadHeldFrame ReadHeld);

    // Bot: HeldFrame is what the batches' frame copies and frozen frames sample.
    void DrawBatches(
        FRDGBuilder& GraphBuilder, const FTarget& Target, FRDGTextureRef HeldFrame, FRDGTextureRef SceneBeforeEffects,
        TConstArrayView<FBatch> Batches);

    static FRDGTextureRef CopySceneBeforeEffects(
        FRDGBuilder& GraphBuilder, const FScreenPassRenderTarget& Output, TConstArrayView<FBatch> Batches);

    FFrameData Data;
    TMap<int32, FMatrix> Shifts;
};
