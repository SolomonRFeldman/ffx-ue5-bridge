using System;
using System.Collections.Generic;


namespace FfxUe5;

// Bot: Where each pixel shader keeps its material parameters inside cb0, read from the shader's own
// reflection data at creation.
internal sealed class SceneMaterialParameters
{
    private const string GlobalsBufferName = "$Globals";
    private const string MaterialColourName = "MaterialColour";
    private const string AlphaThresholdName = "AlphaThreshold";

    private const string SoftParticleScaleName = "softParticleScale";
    private const string SoftParticleContrastName = "softParticleContrast";
    private const string SoftParticleEnabledName = "softParticleEnabled";

    private const int NotPresent = -1;

    private readonly Dictionary<nint, int> _materialColourOffsetByPixelShader = new();
    private readonly Dictionary<nint, int> _alphaThresholdOffsetByPixelShader = new();
    private readonly Dictionary<nint, int> _discardThresholdOffsetByPixelShader = new();
    private readonly Dictionary<nint, int> _softParticleOffsetByPixelShader = new();
    private readonly Dictionary<nint, uint[]> _effectConstantOffsetsByPixelShader = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        _materialColourOffsetByPixelShader[e.PixelShader] = FindOffset(e.Bytecode, MaterialColourName);
        _alphaThresholdOffsetByPixelShader[e.PixelShader] = FindOffset(e.Bytecode, AlphaThresholdName);
        _discardThresholdOffsetByPixelShader[e.PixelShader] = FindUsedOffset(e.Bytecode, AlphaThresholdName);
        _softParticleOffsetByPixelShader[e.PixelShader]     = FindSoftParticleOffset(e.Bytecode);

        uint[]? effectConstantOffsets = FindEffectConstantOffsets(e.Bytecode);
        if (effectConstantOffsets != null) _effectConstantOffsetsByPixelShader[e.PixelShader] = effectConstantOffsets;
        else _effectConstantOffsetsByPixelShader.Remove(e.PixelShader);
    }

    // Bot: Blocks are read whole, so a set only counts when every member starts one.
    private static uint[]? FindEffectConstantOffsets(ReadOnlySpan<byte> bytecode)
    {
        foreach (string[] names in EffectShadingConstants.Sets)
        {
            var offsets = new uint[names.Length];
            bool complete = true;

            for (int i = 0; i < names.Length && complete; i++)
            {
                int offset = FindOffset(bytecode, names[i]);
                complete = offset != NotPresent && offset % EffectShadingConstants.BlockBytes == 0;
                if (complete) offsets[i] = (uint)offset;
            }

            if (complete) return offsets;
        }

        return null;
    }

    public bool TryGetEffectConstantOffsets(nint pixelShader, out uint[] blockOffsets) =>
        _effectConstantOffsetsByPixelShader.TryGetValue(pixelShader, out blockOffsets!);

    private static int FindSoftParticleOffset(ReadOnlySpan<byte> bytecode)
    {
        int scale    = FindOffset(bytecode, SoftParticleScaleName);
        int contrast = FindOffset(bytecode, SoftParticleContrastName);
        int enabled  = FindOffset(bytecode, SoftParticleEnabledName);

        if (scale == NotPresent || contrast == NotPresent || enabled == NotPresent) return NotPresent;
        if (scale % 16 != 0 || contrast - scale != 4 || enabled - scale != 8) return NotPresent;

        return scale;
    }

    public bool TryGetSoftParticleOffset(nint pixelShader, out uint byteOffset) =>
        TryGetOffset(_softParticleOffsetByPixelShader, pixelShader, out byteOffset);

    private static int FindOffset(ReadOnlySpan<byte> bytecode, string name) =>
        DxbcConstantBuffer.TryFindVariableOffset(bytecode, GlobalsBufferName, name, out uint offset)
            ? (int)offset
            : NotPresent;

    private static int FindUsedOffset(ReadOnlySpan<byte> bytecode, string name) =>
        DxbcConstantBuffer.TryFindUsedVariableOffset(bytecode, GlobalsBufferName, name, out uint offset)
            ? (int)offset
            : NotPresent;

    public bool TryGetMaterialColourOffset(nint pixelShader, out uint byteOffset) =>
        TryGetOffset(_materialColourOffsetByPixelShader, pixelShader, out byteOffset);

    // Bot: FFX sets AlphaThreshold even for a shader that never reads it.
    public bool TryGetAlphaThresholdOffset(nint pixelShader, out uint byteOffset) =>
        TryGetOffset(_alphaThresholdOffsetByPixelShader, pixelShader, out byteOffset);

    // Bot: AlphaThreshold only where the shader reads it, so only where it discards below it.
    public bool TryGetDiscardThresholdOffset(nint pixelShader, out uint byteOffset) =>
        TryGetOffset(_discardThresholdOffsetByPixelShader, pixelShader, out byteOffset);

    private static bool TryGetOffset(Dictionary<nint, int> offsets, nint pixelShader, out uint byteOffset)
    {
        byteOffset = 0;

        if (!offsets.TryGetValue(pixelShader, out int offset) || offset == NotPresent) return false;

        byteOffset = (uint)offset;
        return true;
    }
}
