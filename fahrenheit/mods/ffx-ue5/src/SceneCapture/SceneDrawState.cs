using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: The bound D3D state every classifier reads, fetched once per draw. Release must be called
// for every Capture: the shader getters return references.
internal readonly unsafe struct SceneDrawState
{
    public required nint VertexShader { get; init; }
    public required nint PixelShader  { get; init; }

    public required bool                            HasBlendState { get; init; }
    public required D3D11_RENDER_TARGET_BLEND_DESC  Blend         { get; init; }

    public bool IsBlending => HasBlendState && Blend.BlendEnable;

    public static SceneDrawState Capture(ID3D11DeviceContext* deviceContext)
    {
        uint classInstanceCount = 0;

        nint vertexShader = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_VSGetShader(deviceContext)
            .fnptr!(deviceContext, &vertexShader, 0, &classInstanceCount);

        nint pixelShader = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetShader(deviceContext)
            .fnptr!(deviceContext, &pixelShader, 0, &classInstanceCount);

        return new SceneDrawState
        {
            VertexShader  = vertexShader,
            PixelShader   = pixelShader,
            HasBlendState = TryReadBlendDesc(deviceContext, out D3D11_RENDER_TARGET_BLEND_DESC blend),
            Blend         = blend,
        };
    }

    public void Release()
    {
        if (VertexShader != 0) FfxD3D11Calls.ComRelease(VertexShader).fnptr!(VertexShader);
        if (PixelShader  != 0) FfxD3D11Calls.ComRelease(PixelShader).fnptr!(PixelShader);
    }

    private static bool TryReadBlendDesc(
        ID3D11DeviceContext* deviceContext, out D3D11_RENDER_TARGET_BLEND_DESC target)
    {
        target = default;

        nint   blendState  = 0;
        float* blendFactor = stackalloc float[4];
        uint   sampleMask  = 0;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetBlendState(deviceContext)
            .fnptr!(deviceContext, &blendState, blendFactor, &sampleMask);

        // Bot: Nothing bound is the D3D default, which does not blend.
        if (blendState == 0) return false;

        try
        {
            D3D11_BLEND_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc(blendState).fnptr!(blendState, &desc);

            target = desc.RenderTarget._0;
            return true;
        }
        finally { FfxD3D11Calls.ComRelease(blendState).fnptr!(blendState); }
    }
}
