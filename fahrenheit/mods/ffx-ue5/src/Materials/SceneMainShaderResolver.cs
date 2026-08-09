using System.Collections.Generic;

using Fahrenheit.Events;

namespace FfxUe5;

// Identifies which main FFX effect a draw belongs to by hashing its pixel shader bytecode.
internal sealed class SceneMainShaderResolver
{
    private readonly Dictionary<nint, FfxMainShader> _mainByPixelShader = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        _mainByPixelShader[e.PixelShader] =
            FfxMainShaderTable.Resolve(UiShaderClassifier.FnvHashBytes(e.Bytecode));
    }

    public FfxMainShader Resolve(nint pixelShader)
    {
        return _mainByPixelShader.TryGetValue(pixelShader, out FfxMainShader main)
            ? main
            : FfxMainShader.Unknown;
    }
}
