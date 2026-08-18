using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Resolves the material identity of the draw currently bound on the pipeline - shader, texture,
// material slot, state flags - into the record UE5 receives for it.
internal sealed unsafe class SceneDrawRecordBuilder
{
    private readonly PipelineStateShadow _pipeline;
    private readonly SceneBlendClassifier _blendClassifier;
    private readonly SceneCullClassifier _cullClassifier;
    private readonly MainShaderResolver _mainResolver;
    private readonly SceneMaterialParameters _materialParameters;
    private readonly SceneMaterialSlotCapture _materialSlots;
    private readonly SceneMaterialProbe _materialProbe;
    private readonly SceneTextureShare _textureShare;
    private readonly MeshGeometryIdentity _geometryIdentity;

    public SceneDrawRecordBuilder(
        PipelineStateShadow pipeline,
        SceneBlendClassifier blendClassifier,
        SceneCullClassifier cullClassifier,
        MainShaderResolver mainResolver,
        SceneMaterialParameters materialParameters,
        SceneMaterialSlotCapture materialSlots,
        SceneMaterialProbe materialProbe,
        SceneTextureShare textureShare,
        MeshGeometryIdentity geometryIdentity)
    {
        _pipeline           = pipeline;
        _blendClassifier    = blendClassifier;
        _cullClassifier     = cullClassifier;
        _mainResolver       = mainResolver;
        _materialParameters = materialParameters;
        _materialSlots      = materialSlots;
        _materialProbe      = materialProbe;
        _textureShare       = textureShare;
        _geometryIdentity   = geometryIdentity;
    }

    public SceneDrawRecord Build(
        ID3D11Device* device,
        ID3D11DeviceContext* deviceContext,
        SceneDrawState state,
        SceneEffectDraw effect,
        SceneBlendMode blendMode,
        bool hasColor,
        uint vertexCount,
        uint byteOffset,
        bool staticGeometry,
        int slot)
    {
        FfxMainShader mainShader = _mainResolver.Resolve(state.PixelShader);
        bool hasMaterialColour =
            _materialParameters.TryGetMaterialColourOffset(state.PixelShader, out uint materialColourOffset);
        bool hasAlphaThreshold =
            _materialParameters.TryGetAlphaThresholdOffset(state.PixelShader, out uint alphaThresholdOffset);
        bool hasAnimLayers =
            _materialParameters.TryGetAnimBlockOffset(state.PixelShader, out uint animBlockOffset);
        bool hasSoftParticleConstants =
            _materialParameters.TryGetSoftParticleOffset(state.PixelShader, out uint softParticleOffset);

        // Bot: MaterialColour wins the one material slot a draw gets, so a blob carrying both
        // would publish the colour block and have it read as soft-particle constants.
        bool hasSoftParticle = effect.IsEffect && hasSoftParticleConstants && !hasMaterialColour;

        // Bot: An effect's artwork register comes from its own blob's RDEF: permutations that sample
        // depth bind ZBufferSampler at t0 and artwork at t1, the rest bind artwork at t0, and
        // the tint-only models sample none.
        int textureId = !effect.IsEffect
            ? _materialProbe.ResolveTextureId(
                  _pipeline.PixelShaderResource(0), device, deviceContext, _textureShare)
            : effect.ArtworkRegister >= 0
                ? _materialProbe.ResolveTextureId(
                      _pipeline.PixelShaderResource(effect.ArtworkRegister), device, deviceContext, _textureShare)
                : -1;
        int[]? animTextureIds = hasAnimLayers ? _materialSlots.ResolveAnimTextureIds(deviceContext, device) : null;

        // Per draw, not per group: materials sharing a texture atlas differ only in cb0.
        int materialSlot = hasMaterialColour
            ? _materialSlots.CaptureMaterial(device, slot, materialColourOffset,
                                             hasAlphaThreshold ? (int)alphaThresholdOffset : -1,
                                             hasAnimLayers ? (int)animBlockOffset : -1)
            : hasSoftParticle
                ? _materialSlots.CaptureSoftParticleBlock(device, slot, softParticleOffset)
                : -1;

        // The anim block travels in the material slot, so layers need one to have been taken.
        if (materialSlot < 0) animTextureIds = null;

        return new SceneDrawRecord
        {
            VertexCount  = vertexCount,
            ByteOffset   = byteOffset,
            TextureId    = textureId,
            BlendMode    = blendMode,
            MainShader   = mainShader,
            Effect       = effect,
            BlendEquation = state.IsBlending
                ? FfxEffectBlendTable.Classify(
                    state.Blend.SrcBlend, state.Blend.DestBlend, state.Blend.BlendOp)
                : FfxEffectBlend.None,
            MaterialSlot = materialSlot,
            HasAlphaThreshold = hasAlphaThreshold,
            HasSoftParticle = hasSoftParticle && materialSlot >= 0,
            AlphaBlending = _blendClassifier.IsAlphaBlending(state),
            AlphaThresholdComponent = (int)(alphaThresholdOffset & 15u) / 4,
            DoubleSided  = _cullClassifier.IsDoubleSided(_pipeline.RasterizerState),
            Discards     = _blendClassifier.DoesPixelShaderDiscard(state.PixelShader),
            HasColor     = hasColor,
            StaticGeometry = staticGeometry,
            SegmentId    = _geometryIdentity.SegmentIdFor(_pipeline.VertexBuffer),
            RenderTarget = _pipeline.RenderTargetView,
            AnimTextureIds = animTextureIds,
        };
    }
}
