using System;
using System.Collections.Generic;


namespace FfxUe5;

// Bot: Identifies which main FFX effect a draw belongs to by hashing its pixel shader bytecode.
internal sealed class MainShaderResolver
{
    private readonly Dictionary<nint, FfxMainShader> _mainByPixelShader = new();
    private readonly HashSet<nint> _refractingPixelShaders = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        _mainByPixelShader[e.PixelShader] = FfxMainShaderTable.Resolve(FfxShaderHash.Of(e.Bytecode));
        if (e.Bytecode.IndexOf(RefractionSourceName) >= 0) _refractingPixelShaders.Add(e.PixelShader);
        else _refractingPixelShaders.Remove(e.PixelShader);
    }

    public FfxMainShader Resolve(nint pixelShader) =>
        _mainByPixelShader.TryGetValue(pixelShader, out FfxMainShader main) ? main : FfxMainShader.Unknown;

    // Bot: Whether the shader reads FFX's copy of its own frame as what lies behind its surface. The REFRACTION_ENABLED
    // switch is too coarse: its permutations also hold passes that never read it.
    public bool Refracts(nint pixelShader) => _refractingPixelShaders.Contains(pixelShader);

    // Bot: The water shader's name for that copy in its resource bindings.
    private static ReadOnlySpan<byte> RefractionSourceName => "ColorBuffer\0"u8;
}
