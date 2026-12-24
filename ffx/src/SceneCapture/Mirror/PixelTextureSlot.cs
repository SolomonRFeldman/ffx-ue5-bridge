using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: A pixel shader texture slot, borrowed while a draw is replayed reading something else there.
internal static unsafe class PixelTextureSlot
{
    // Bot: Holds a reference, which Restore gives up.
    public static nint Take(ID3D11DeviceContext* deviceContext, uint slot)
    {
        nint view = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetShaderResources(deviceContext).fnptr!(deviceContext, slot, 1, &view);
        return view;
    }

    public static void Set(ID3D11DeviceContext* deviceContext, uint slot, nint view) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetShaderResources(deviceContext).fnptr!(deviceContext, slot, 1, &view);

    public static void Restore(ID3D11DeviceContext* deviceContext, uint slot, nint taken)
    {
        Set(deviceContext, slot, taken);
        GpuTexture.Release(taken);
    }
}
