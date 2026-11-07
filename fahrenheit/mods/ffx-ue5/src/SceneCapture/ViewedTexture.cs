using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: The description of the 2D texture a D3D11 view looks at.
internal static unsafe class ViewedTexture
{
    public static bool TryDescribe(nint view, out D3D11_TEXTURE2D_DESC desc)
    {
        desc = default;
        if (view == 0) return false;

        nint resource = 0;
        FfxD3D11Calls.D3D11_ID3D11View_GetResource(view).fnptr!(view, &resource);
        if (resource == 0) return false;

        try
        {
            D3D11_TEXTURE2D_DESC described;
            FfxD3D11Calls.D3D11_ID3D11Texture2D_GetDesc(resource).fnptr!(resource, &described);
            desc = described;
            return true;
        }
        finally
        {
            FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
        }
    }
}
