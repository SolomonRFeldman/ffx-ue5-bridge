using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Whether a draw is depth-tested. Interface is a painter-ordered overlay and turns depth off; scene
// effects test against the scene so geometry can occlude them.
internal static unsafe class DrawDepthState
{
    public static bool TestsDepth(ID3D11DeviceContext* deviceContext)
    {
        nint state = 0;
        uint stencilRef = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetDepthStencilState(deviceContext)
            .fnptr!(deviceContext, &state, &stencilRef);

        // Null means the D3D default state is bound, which has depth testing on.
        if (state == 0) return true;

        try
        {
            D3D11_DEPTH_STENCIL_DESC desc = default;
            FfxD3D11Calls.D3D11_ID3D11DepthStencilState_GetDesc(state).fnptr!(state, &desc);
            return desc.DepthEnable;
        }
        finally { FfxD3D11Calls.ComRelease(state).fnptr!(state); }
    }
}
