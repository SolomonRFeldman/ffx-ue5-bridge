using System.Collections.Generic;

using Fahrenheit.Events;

namespace FfxUe5;

// Identifies which main FFX effect and switch set a draw belongs to by hashing its pixel shader
// bytecode against the shipped permutation files.
internal sealed class SceneMainShaderResolver
{
    private readonly Dictionary<nint, (FfxMainShader Main, FfxShaderSwitches Switches)> _identityByPixelShader = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        ulong hash = UiShaderClassifier.FnvHashBytes(e.Bytecode);
        _identityByPixelShader[e.PixelShader] =
            (FfxMainShaderTable.Resolve(hash), FfxMainShaderTable.ResolveSwitches(hash));
    }

    public FfxMainShader Resolve(nint pixelShader)
    {
        return _identityByPixelShader.TryGetValue(pixelShader, out (FfxMainShader Main, FfxShaderSwitches Switches) identity)
            ? identity.Main
            : FfxMainShader.Unknown;
    }

    public FfxShaderSwitches ResolveSwitches(nint pixelShader)
    {
        return _identityByPixelShader.TryGetValue(pixelShader, out (FfxMainShader Main, FfxShaderSwitches Switches) identity)
            ? identity.Switches
            : FfxShaderSwitches.None;
    }
}
