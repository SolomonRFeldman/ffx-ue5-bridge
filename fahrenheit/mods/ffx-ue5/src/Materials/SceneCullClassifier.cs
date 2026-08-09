using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Reads two-sidedness from the bound rasterizer state. DOUBLE_SIDED emits no shader code - both
// variants compile to identical blobs - so it cannot be resolved by bytecode hash the way
// ALPHA_ENABLED is. It survives only as the CullMode the permutation's rasterizer desc sets.
internal sealed unsafe class SceneCullClassifier
{
    public bool IsDoubleSided(ID3D11DeviceContext* deviceContext)
    {
        if (deviceContext == null) return false;

        nint rasterizerState = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_RSGetState(deviceContext).fnptr!(deviceContext, &rasterizerState);

        // Nothing bound means the D3D11 default, which culls. FFX culls front faces, never back.
        if (rasterizerState == 0) return false;

        try
        {
            D3D11_RASTERIZER_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11RasterizerState_GetDesc(rasterizerState).fnptr!(rasterizerState, &desc);
            return desc.CullMode == D3D11_CULL_MODE.D3D11_CULL_NONE;
        }
        finally
        {
            FfxD3D11Calls.ComRelease(rasterizerState).fnptr!(rasterizerState);
        }
    }
}
