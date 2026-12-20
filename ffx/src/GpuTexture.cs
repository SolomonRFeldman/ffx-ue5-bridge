using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Creates and releases the mod's own single-mip 2D textures; shared ones are made for UE5 to open by NT handle.
internal static unsafe class GpuTexture
{
    public static ID3D11Texture2D* Create(
        FhLogger logger, ID3D11Device* device, string name, uint width, uint height,
        DXGI_FORMAT format, D3D11_BIND_FLAG bindFlags, bool shared)
    {
        var desc = new D3D11_TEXTURE2D_DESC
        {
            Width      = width,
            Height     = height,
            MipLevels  = 1,
            ArraySize  = 1,
            Format     = format,
            SampleDesc = new DXGI_SAMPLE_DESC { Count = 1, Quality = 0 },
            Usage      = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags  = bindFlags,
            MiscFlags  = shared
                ? D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED
                | D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED_NTHANDLE
                : default,
        };

        ID3D11Texture2D* texture = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D(device)
            .fnptr!(device, &desc, null, &texture);
        if (hr == HRESULT.S_OK && texture != null) return texture;

        logger.Warning($"[texture] '{name}' CreateTexture2D ({width}x{height} {format}) failed: 0x{(uint)hr:X8}");
        return null;
    }

    public static void Release(nint resource)
    {
        if (resource != 0) FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
    }
}
