using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Numerics;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Records how FFX draws each segment of the models UE5 realizes, for the store ffx.realized-looks. UE5 hides a realized model's draws, but FFX still makes them, so its texture,
// AlphaThreshold, MaterialColour, blending and CHR_TEXTURE_ANIMATION patches are read from each one. Only main-pass draws:
// FFX draws characters a second time, depth test off, into its shadow map. A part FFX hides it stops drawing, so each
// segment's hidden flag is read apart from its draws.
internal sealed unsafe class RealizedLookCapture
{
    // Bot: In a PMeshSegment: FFX sets it on every segment of a part it hides (FUN_0063bc80).
    private const int SegmentHidden = 0x14;

    private sealed record Look(SegmentPaint Paint, TexturePatch[] Patches);

    private readonly StoreSender<RealizedLooks> _store = Ue5Channels.SendStore<RealizedLooks>("ffx.realized-looks");

    private readonly RealizedGeometryMirror     _geometry;
    private readonly PipelineStateShadow        _pipeline;
    private readonly BoundPixelConstants        _constants;
    private readonly SceneMaterialParameters    _materialParameters;
    private readonly ChrTextureAnimationCapture _textureAnimation;
    private readonly SceneMaterialProbe         _materialProbe;
    private readonly SceneTextureShare          _textureShare;
    private readonly BlendStateUse              _blendStates = new();

    private readonly ConcurrentDictionary<RealizedSegment, Look> _looks = new();
    private readonly ConcurrentDictionary<ushort, byte>            _changedModels = new();
    private readonly HashSet<RealizedSegment>                      _hidden = new();

    public RealizedLookCapture(RealizedGeometryMirror geometry, PipelineStateShadow pipeline, BoundPixelConstants constants,
                               SceneMaterialParameters materialParameters, ChrTextureAnimationCapture textureAnimation,
                               SceneMaterialProbe materialProbe, SceneTextureShare textureShare)
    {
        _geometry           = geometry;
        _pipeline           = pipeline;
        _constants          = constants;
        _materialParameters = materialParameters;
        _textureAnimation   = textureAnimation;
        _materialProbe      = materialProbe;
        _textureShare       = textureShare;
    }

    // Bot: Draw thread, before FFX's draw.
    public void OnDraw(ID3D11DeviceContext* deviceContext, ID3D11Device* device, nint segment, nint pixelShader)
    {
        if (segment == 0 || !_geometry.SegmentsByAddress.TryGetValue(segment, out RealizedSegment realized)) return;
        if (SceneEffectClassifier.DepthUseOf(_pipeline.DepthStencilState) == SceneEffectClassifier.EffectDepthUse.Ignores) return;

        nint textureView = _pipeline.PixelShaderResource(0);
        if (textureView == 0) return;

        if (!TryReadPaint(deviceContext, device, textureView, pixelShader, out SegmentPaint paint)) return;
        Span<TexturePatch> patches = stackalloc TexturePatch[ChrTextureAnimationCapture.PatchCount];
        ReadPatches(patches, deviceContext, device, pixelShader);

        if (_looks.TryGetValue(realized, out Look? known) && paint == known.Paint && patches.SequenceEqual(known.Patches)) return;

        _looks[realized] = new Look(paint, patches.ToArray());
        _changedModels[realized.ModelId] = 0;
    }

    // Bot: Game thread. Drops a model's looks when its geometry is published or withdrawn, so a republished model
    // starts over from its next draws.
    public void Forget(ushort modelId)
    {
        _changedModels.TryRemove(modelId, out _);
        foreach (RealizedSegment segment in _looks.Keys)
        {
            if (segment.ModelId == modelId) _looks.TryRemove(segment, out _);
        }
        _hidden.RemoveWhere(segment => segment.ModelId == modelId);
        if (!_geometry.IsPublished(modelId)) _store.Remove(RealizedStoreKeys.Of(modelId));
    }

    // Bot: Game thread. Republishes the looks of each published model drawn differently, or hidden, since the last call.
    public void Publish()
    {
        foreach ((nint address, RealizedSegment segment) in _geometry.SegmentsByAddress)
        {
            bool hidden = *(byte*)(address + SegmentHidden) != 0;
            if (hidden ? _hidden.Add(segment) : _hidden.Remove(segment)) _changedModels[segment.ModelId] = 0;
        }

        foreach (ushort modelId in _changedModels.Keys)
        {
            _changedModels.TryRemove(modelId, out _);
            if (_geometry.IsPublished(modelId)) _store.Set(RealizedStoreKeys.Of(modelId), LooksOf(modelId));
        }
    }

    private RealizedLooks LooksOf(ushort modelId)
    {
        List<RealizedSegmentLook> segments = new();
        foreach ((RealizedSegment segment, Look look) in _looks)
        {
            if (segment.ModelId == modelId) segments.Add(new RealizedSegmentLook(segment.Mesh, segment.Segment, _hidden.Contains(segment), look.Paint, look.Patches));
        }
        return new RealizedLooks(FfxSession.Id, segments.ToArray());
    }

    // Bot: FFX cuts holes in a blended segment by the shader's discard, and in a solid one by alpha to coverage, whose
    // shader never reads the AlphaThreshold FFX still sets.
    private bool TryGetCutoffOffset(nint pixelShader, out uint byteOffset) =>
        _blendStates.CutsOut(_pipeline.BlendState)
            ? _materialParameters.TryGetAlphaThresholdOffset(pixelShader, out byteOffset)
            : _materialParameters.TryGetDiscardThresholdOffset(pixelShader, out byteOffset);

    private bool TryReadPaint(ID3D11DeviceContext* deviceContext, ID3D11Device* device, nint textureView, nint pixelShader, out SegmentPaint paint)
    {
        paint = default;
        if (!_materialParameters.TryGetMaterialColourOffset(pixelShader, out uint colourOffset)) return false;
        if (!_constants.TryOpen(out PixelConstants constants)) return false;
        if (!constants.TryRead(colourOffset, out Vector4 colour)) return false;

        float threshold = 0.0f;
        if (TryGetCutoffOffset(pixelShader, out uint thresholdOffset)
         && !constants.TryRead(thresholdOffset, out threshold)) return false;

        paint = new SegmentPaint(ResolveTextureId(textureView, deviceContext, device), threshold,
                                 new MaterialColour(colour.X, colour.Y, colour.Z, colour.W), _blendStates.Blends(_pipeline.BlendState));
        return true;
    }

    private void ReadPatches(Span<TexturePatch> patches, ID3D11DeviceContext* deviceContext, ID3D11Device* device, nint pixelShader)
    {
        Span<ChrTexturePatch> drawn = stackalloc ChrTexturePatch[ChrTextureAnimationCapture.PatchCount];
        bool animated = _textureAnimation.TryRead(pixelShader, drawn);

        for (int index = 0; index < patches.Length; index++)
        {
            ChrTexturePatch patch = animated ? drawn[index] : default;
            int textureId = patch.View != 0 ? ResolveTextureId(patch.View, deviceContext, device) : -1;
            patches[index] = new TexturePatch(textureId, new Vector4(patch.TranslateU, patch.TranslateV, patch.ScaleU, patch.ScaleV),
                                              textureId != -1 ? patch.Weight : 0.0f);
        }
    }

    private int ResolveTextureId(nint view, ID3D11DeviceContext* deviceContext, ID3D11Device* device) =>
        _materialProbe.ResolveTextureId(view, device, deviceContext, _textureShare);
}
