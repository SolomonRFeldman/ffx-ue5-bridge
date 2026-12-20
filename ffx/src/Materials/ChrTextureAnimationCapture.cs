using System;
using System.Collections.Generic;
using System.Numerics;

namespace FfxUe5;

// Bot: One CHR_TEXTURE_ANIMATION patch as a draw binds it: a texture stamped over the base texture where
// (uv - Translate) / Scale falls inside the unit square, blended in by Weight.
internal readonly record struct ChrTexturePatch(nint View, float TranslateU, float TranslateV, float ScaleU, float ScaleV, float Weight);

// Bot: Reads the CHR_TEXTURE_ANIMATION patches a character draw binds: each patch's texture slot and its cb0 parameters,
// located per pixel shader from the shader's own reflection data.
internal sealed class ChrTextureAnimationCapture
{
    public const int PatchCount = 6;

    private const string GlobalsBufferName = "$Globals";

    private readonly record struct PatchLayout(uint TextureSlot, uint TranslateOffset, uint ScaleOffset, uint WeightOffset);

    private readonly PipelineStateShadow _pipeline;
    private readonly BoundPixelConstants _constants;

    private readonly Dictionary<nint, PatchLayout[]> _layoutByPixelShader = new();

    public ChrTextureAnimationCapture(PipelineStateShadow pipeline, BoundPixelConstants constants)
    {
        _pipeline  = pipeline;
        _constants = constants;
    }

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        PatchLayout[]? layout = FindLayout(e.Bytecode);
        if (layout != null) _layoutByPixelShader[e.PixelShader] = layout;
        else                _layoutByPixelShader.Remove(e.PixelShader);
    }

    // Bot: Draw thread. False when the pixel shader has no patches or its cb0 hasn't been seen yet.
    public bool TryRead(nint pixelShader, Span<ChrTexturePatch> patches)
    {
        if (!_layoutByPixelShader.TryGetValue(pixelShader, out PatchLayout[]? layout)) return false;

        if (!_constants.TryOpen(out PixelConstants constants)) return false;

        for (int patch = 0; patch < PatchCount; patch++)
        {
            PatchLayout at = layout[patch];
            if (!constants.TryRead(at.TranslateOffset, out Vector2 translate)
             || !constants.TryRead(at.ScaleOffset, out Vector2 scale)
             || !constants.TryRead(at.WeightOffset, out float weight)) return false;

            patches[patch] = new ChrTexturePatch(_pipeline.PixelShaderResource((int)at.TextureSlot), translate.X, translate.Y, scale.X, scale.Y, weight);
        }
        return true;
    }

    // Bot: ChrLit names its patch rectangles AnimTranslate_GAME / AnimScale_GAME in some variants and _MAYA in others,
    // with identical math. The first patch's names carry no number (AnimSampler, AnimTranslate_GAME); its weight is layer1.
    private static readonly string[] RectangleNameSuffixes = ["_GAME", "_MAYA"];

    private static PatchLayout[]? FindLayout(ReadOnlySpan<byte> bytecode)
    {
        foreach (string suffix in RectangleNameSuffixes)
        {
            PatchLayout[]? layout = FindLayout(bytecode, suffix);
            if (layout != null) return layout;
        }
        return null;
    }

    private static PatchLayout[]? FindLayout(ReadOnlySpan<byte> bytecode, string rectangleNameSuffix)
    {
        var layout = new PatchLayout[PatchCount];
        for (int patch = 0; patch < PatchCount; patch++)
        {
            string number = patch == 0 ? "" : (patch + 1).ToString();

            if (!DxbcBoundResources.TryFindTextureSlot(bytecode, "AnimSampler" + number, out uint slot)
             || !DxbcConstantBuffer.TryFindVariableOffset(bytecode, GlobalsBufferName, "AnimTranslate" + rectangleNameSuffix + number, out uint translate)
             || !DxbcConstantBuffer.TryFindVariableOffset(bytecode, GlobalsBufferName, "AnimScale" + rectangleNameSuffix + number, out uint scale)
             || !DxbcConstantBuffer.TryFindVariableOffset(bytecode, GlobalsBufferName, $"layer{patch + 1}", out uint weight)) return null;

            layout[patch] = new PatchLayout(slot, translate, scale, weight);
        }
        return layout;
    }
}
