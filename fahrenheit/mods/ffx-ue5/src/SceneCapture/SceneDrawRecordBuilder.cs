using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Resolves the material identity of the draw currently bound on the pipeline - shader, texture,
// material slot, state flags - into the record UE5 receives for it.
internal sealed unsafe class SceneDrawRecordBuilder
{
    private readonly FhLogger _logger;
    private readonly PipelineStateShadow _pipeline;
    private readonly MainShaderResolver _mainResolver;
    private readonly SceneMaterialParameters _materialParameters;
    private readonly SceneMaterialSlotCapture _materialSlots;
    private readonly SceneMaterialProbe _materialProbe;
    private readonly SceneTextureShare _textureShare;
    private int _unheldFrameCopies;

    public SceneDrawRecordBuilder(
        FhLogger logger,
        PipelineStateShadow pipeline,
        MainShaderResolver mainResolver,
        SceneMaterialParameters materialParameters,
        SceneMaterialSlotCapture materialSlots,
        SceneMaterialProbe materialProbe,
        SceneTextureShare textureShare)
    {
        _logger             = logger;
        _pipeline           = pipeline;
        _mainResolver       = mainResolver;
        _materialParameters = materialParameters;
        _materialSlots      = materialSlots;
        _materialProbe      = materialProbe;
        _textureShare       = textureShare;
    }

    public SceneDrawRecord Build(
        ID3D11Device* device,
        ID3D11DeviceContext* deviceContext,
        SceneDrawState state,
        SceneEffectDraw effect,
        uint vertexCount,
        uint byteOffset,
        int slot)
    {
        FfxMainShader mainShader = _mainResolver.Resolve(state.PixelShader);
        bool hasMaterialColour =
            _materialParameters.TryGetMaterialColourOffset(state.PixelShader, out uint materialColourOffset);
        bool hasAlphaThreshold =
            _materialParameters.TryGetAlphaThresholdOffset(state.PixelShader, out uint alphaThresholdOffset);
        bool hasSoftParticleConstants =
            _materialParameters.TryGetSoftParticleOffset(state.PixelShader, out uint softParticleOffset);

        // Bot: MaterialColour wins the one material slot a draw gets, so a blob carrying both
        // would publish the colour block and have it read as soft-particle constants.
        bool hasSoftParticle = effect.IsEffect && hasSoftParticleConstants && !hasMaterialColour;

        // Bot: An effect's artwork register comes from its own blob's RDEF: permutations that sample
        // depth bind ZBufferSampler at t0 and artwork at t1, the rest bind artwork at t0, and
        // the tint-only models sample none.
        bool isTransitionLayer = mainShader == FfxMainShader.Brokenscreen && effect.IsEffect;
        bool isDistortionLayer = effect.IsEffect && FrameLayerMarkers.CurrentKind == FrameLayerKind.Distortion;
        bool isTransparentLayer = effect.IsEffect && FrameLayerMarkers.CurrentKind == FrameLayerKind.Transparent;
        bool samplesFrozenFrame = isTransitionLayer && effect.ArtworkRegister >= 0;
        HeldFrame frameCopySource = !isTransitionLayer && effect.IsEffect && effect.ArtworkRegister >= 0
            ? FrameCopySource(_pipeline.PixelShaderResource(effect.ArtworkRegister))
            : HeldFrame.None;

        int textureId = samplesFrozenFrame || frameCopySource != HeldFrame.None
            ? -1
            : !effect.IsEffect
            ? _materialProbe.ResolveTextureId(
                  _pipeline.PixelShaderResource(0), device, deviceContext, _textureShare)
            : effect.ArtworkRegister >= 0
                ? _materialProbe.ResolveTextureId(
                      _pipeline.PixelShaderResource(effect.ArtworkRegister), device, deviceContext, _textureShare)
                : -1;

        // Per draw, not per group: materials sharing a texture atlas differ only in cb0.
        int materialSlot = hasMaterialColour
            ? _materialSlots.CaptureMaterial(device, slot, materialColourOffset,
                                             hasAlphaThreshold ? (int)alphaThresholdOffset : -1)
            : hasSoftParticle
                ? _materialSlots.CaptureSoftParticleBlock(device, slot, softParticleOffset)
                : -1;

        float[]? effectConstants = effect.IsEffect
            && _materialParameters.TryGetEffectConstantOffsets(state.PixelShader, out uint[] effectConstantOffsets)
            ? _materialSlots.CaptureEffectConstants(effectConstantOffsets)
            : null;

        return new SceneDrawRecord
        {
            VertexCount  = vertexCount,
            ByteOffset   = byteOffset,
            TextureId    = textureId,
            MainShader   = mainShader,
            Effect       = effect,
            BlendEquation = state.IsBlending
                ? FfxEffectBlendTable.Classify(
                    state.Blend.SrcBlend, state.Blend.DestBlend, state.Blend.BlendOp)
                : FfxEffectBlend.None,
            EffectConstants = effectConstants,
            MaterialSlot = materialSlot,
            HasAlphaThreshold = hasAlphaThreshold,
            HasSoftParticle = hasSoftParticle && materialSlot >= 0,
            SamplesFrozenFrame = samplesFrozenFrame,
            FrameCopySource = frameCopySource,
            IsTransitionLayer = isTransitionLayer,
            IsDistortionLayer = isDistortionLayer,
            IsTransparentLayer = isTransparentLayer,
            LayerRun = FrameLayerMarkers.CurrentRun,
            AlphaThresholdComponent = (int)(alphaThresholdOffset & 15u) / 4,
            RenderTarget = _pipeline.RenderTargetView,
        };
    }

    // Bot: FFX's refraction and distortion effects (the Besaid falls' sheets, Fira) bind one of the frames FFX holds as
    // their artwork: "D3D11FrameBuffer" is rt+0xac, "FrameBuffer" rt+0xa8 (material binder FUN_006a3b50). A
    // frame-sized render target that is none of them is a copy UE5 has no frame for.
    private HeldFrame FrameCopySource(nint artworkView)
    {
        HeldFrame held = FfxRenderTargets.OfView(artworkView);
        if (held != HeldFrame.None) return held;
        if (IsFrameSizedTarget(artworkView, _pipeline.RenderTargetView) && ++_unheldFrameCopies % 600 == 1)
            _logger.Warning($"[effects] an effect samples a frame-sized target that is none of FFX's held frames; drawn with it as art ({_unheldFrameCopies} so far)");
        return HeldFrame.None;
    }

    private static bool IsFrameSizedTarget(nint artworkView, nint renderTargetView)
    {
        if (!ViewedTexture.TryDescribe(artworkView, out D3D11_TEXTURE2D_DESC artwork)) return false;
        if (!ViewedTexture.TryDescribe(renderTargetView, out D3D11_TEXTURE2D_DESC target)) return false;

        bool isRenderTarget = (artwork.BindFlags & D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET) != 0;
        return isRenderTarget && artwork.Width == target.Width && artwork.Height == target.Height;
    }
}
