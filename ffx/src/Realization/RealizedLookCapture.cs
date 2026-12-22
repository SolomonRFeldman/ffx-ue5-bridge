using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.IO;
using System.Numerics;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Records how FFX draws each segment of the models UE5 realizes and mirrors it as the model's 'FXLK' looks, read
// by the plugin's FFXRealizedLooks.h. UE5 hides a realized model's draws, but FFX still makes them, so its texture,
// AlphaThreshold, MaterialColour, blending and CHR_TEXTURE_ANIMATION patches are read from each one. Only main-pass draws:
// FFX draws characters a second time, depth test off, into its shadow map. A part FFX hides it stops drawing, so each
// segment's hidden flag is read apart from its draws.
internal sealed unsafe class RealizedLookCapture
{
    private const uint   PayloadMagic   = 0x4B4C5846; // 'FXLK'
    private const ushort PayloadVersion = 4;

    // Bot: In a PMeshSegment: FFX sets it on every segment of a part it hides (FUN_0063bc80).
    private const int SegmentHidden = 0x14;

    // Bot: A segment's look in its payload layout: i32 texture id, f32 alpha threshold, f32 x4 MaterialColour,
    // i32 1 where FFX blends it or 0, then per patch i32 texture id, f32 translate u, v, scale u, v and weight. Texture ids name the
    // FFX_GPU_Texture_<session>_<id> shares; a missing texture is -1, and a patch without one weighs 0.
    private const int BlendsAt   = sizeof(int) + 5 * sizeof(float);
    private const int PatchesAt  = BlendsAt + sizeof(int);
    private const int PatchBytes = sizeof(int) + 5 * sizeof(float);
    private const int LookBytes  = PatchesAt + ChrTextureAnimationCapture.PatchCount * PatchBytes;

    private readonly RealizedGeometryMirror     _geometry;
    private readonly PipelineStateShadow        _pipeline;
    private readonly BoundPixelConstants        _constants;
    private readonly SceneMaterialParameters    _materialParameters;
    private readonly ChrTextureAnimationCapture _textureAnimation;
    private readonly SceneMaterialProbe         _materialProbe;
    private readonly SceneTextureShare          _textureShare;
    private readonly BlendStateUse              _blendStates = new();

    private readonly ConcurrentDictionary<RealizedSegment, byte[]> _looks = new();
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

        Span<byte> look = stackalloc byte[LookBytes];
        if (!TryWriteLook(look, deviceContext, device, textureView, pixelShader)) return;

        if (_looks.TryGetValue(realized, out byte[]? known) && look.SequenceEqual(known)) return;

        _looks[realized] = look.ToArray();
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
    }

    // Bot: Game thread. Republishes the looks of each published model drawn differently, or hidden, since the last call.
    public void Publish(MirrorStore store)
    {
        foreach ((nint address, RealizedSegment segment) in _geometry.SegmentsByAddress)
        {
            bool hidden = *(byte*)(address + SegmentHidden) != 0;
            if (hidden ? _hidden.Add(segment) : _hidden.Remove(segment)) _changedModels[segment.ModelId] = 0;
        }

        foreach (ushort modelId in _changedModels.Keys)
        {
            _changedModels.TryRemove(modelId, out _);
            if (_geometry.IsPublished(modelId)) store.Publish(RealizedStoreKeys.Looks(modelId), Payload(modelId));
        }
    }

    // Bot: u32 magic, u16 version, u16 patch count, u32 session, i32 segment count, then per segment u16 mesh, u16
    // segment, i32 1 where FFX hides it or 0, and its look.
    private byte[] Payload(ushort modelId)
    {
        List<(RealizedSegment Segment, byte[] Look)> entries = new();
        foreach ((RealizedSegment segment, byte[] look) in _looks)
        {
            if (segment.ModelId == modelId) entries.Add((segment, look));
        }

        using MemoryStream stream = new();
        using BinaryWriter writer = new(stream);
        writer.Write(PayloadMagic);
        writer.Write(PayloadVersion);
        writer.Write((ushort)ChrTextureAnimationCapture.PatchCount);
        writer.Write(FfxSession.Id);
        writer.Write(entries.Count);
        foreach ((RealizedSegment segment, byte[] look) in entries)
        {
            writer.Write(segment.Mesh);
            writer.Write(segment.Segment);
            writer.Write(_hidden.Contains(segment) ? 1 : 0);
            writer.Write(look);
        }
        writer.Flush();
        return stream.ToArray();
    }

    // Bot: FFX cuts holes in a blended segment by the shader's discard, and in a solid one by alpha to coverage, whose
    // shader never reads the AlphaThreshold FFX still sets.
    private bool TryGetCutoffOffset(nint pixelShader, out uint byteOffset) =>
        _blendStates.CutsOut(_pipeline.BlendState)
            ? _materialParameters.TryGetAlphaThresholdOffset(pixelShader, out byteOffset)
            : _materialParameters.TryGetDiscardThresholdOffset(pixelShader, out byteOffset);

    private bool TryWriteLook(Span<byte> look, ID3D11DeviceContext* deviceContext, ID3D11Device* device, nint textureView, nint pixelShader)
    {
        if (!_materialParameters.TryGetMaterialColourOffset(pixelShader, out uint colourOffset)) return false;
        if (!_constants.TryOpen(out PixelConstants constants)) return false;
        if (!constants.TryRead(colourOffset, out Vector4 colour)) return false;

        float threshold = 0.0f;
        if (TryGetCutoffOffset(pixelShader, out uint thresholdOffset)
         && !constants.TryRead(thresholdOffset, out threshold)) return false;

        BitConverter.TryWriteBytes(look,       ResolveTextureId(textureView, deviceContext, device));
        BitConverter.TryWriteBytes(look[4..],  threshold);
        BitConverter.TryWriteBytes(look[8..],  colour.X);
        BitConverter.TryWriteBytes(look[12..], colour.Y);
        BitConverter.TryWriteBytes(look[16..], colour.Z);
        BitConverter.TryWriteBytes(look[20..], colour.W);
        BitConverter.TryWriteBytes(look[BlendsAt..], _blendStates.Blends(_pipeline.BlendState) ? 1 : 0);

        Span<ChrTexturePatch> patches = stackalloc ChrTexturePatch[ChrTextureAnimationCapture.PatchCount];
        bool animated = _textureAnimation.TryRead(pixelShader, patches);

        for (int patch = 0; patch < ChrTextureAnimationCapture.PatchCount; patch++)
        {
            Span<byte> at = look.Slice(PatchesAt + patch * PatchBytes, PatchBytes);
            ChrTexturePatch read = animated ? patches[patch] : default;
            int textureId = read.View != 0 ? ResolveTextureId(read.View, deviceContext, device) : -1;

            BitConverter.TryWriteBytes(at,         textureId);
            BitConverter.TryWriteBytes(at[4..],    read.TranslateU);
            BitConverter.TryWriteBytes(at[8..],    read.TranslateV);
            BitConverter.TryWriteBytes(at[12..],   read.ScaleU);
            BitConverter.TryWriteBytes(at[16..],   read.ScaleV);
            BitConverter.TryWriteBytes(at[20..],   textureId != -1 ? read.Weight : 0.0f);
        }
        return true;
    }

    private int ResolveTextureId(nint view, ID3D11DeviceContext* deviceContext, ID3D11Device* device) =>
        _materialProbe.ResolveTextureId(view, device, deviceContext, _textureShare);
}
