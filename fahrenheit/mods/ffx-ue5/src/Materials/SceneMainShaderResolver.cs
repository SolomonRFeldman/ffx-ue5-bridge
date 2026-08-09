using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit.Events;

namespace FfxUe5;

// Identifies which main FFX effect a draw belongs to by hashing its pixel shader bytecode.
// Resolved once at shader creation and cached, so a draw costs one PSGetShader and a lookup.
internal sealed unsafe class SceneMainShaderResolver
{
    private readonly Dictionary<nint, FfxMainShader> _mainByPixelShader = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        _mainByPixelShader[e.PixelShader] =
            FfxMainShaderTable.Resolve(UiShaderClassifier.FnvHashBytes(e.Bytecode));
    }

    public FfxMainShader Resolve(ID3D11DeviceContext* deviceContext)
    {
        if (deviceContext == null) return FfxMainShader.Unknown;

        nint pixelShader = 0;
        uint classInstanceCount = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetShader(deviceContext)
            .fnptr!(deviceContext, &pixelShader, 0, &classInstanceCount);
        if (pixelShader == 0) return FfxMainShader.Unknown;

        try
        {
            return _mainByPixelShader.TryGetValue(pixelShader, out FfxMainShader main)
                ? main
                : FfxMainShader.Unknown;
        }
        finally
        {
            FfxD3D11Calls.ComRelease(pixelShader).fnptr!(pixelShader);
        }
    }
}
