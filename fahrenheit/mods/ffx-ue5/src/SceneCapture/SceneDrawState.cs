using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: The bound D3D state every classifier reads, taken from PipelineStateShadow. Every pointer is
// borrowed, so nothing here addrefs or releases.
internal readonly unsafe struct SceneDrawState
{
    public required nint VertexShader { get; init; }
    public required nint PixelShader  { get; init; }

    public required bool                            HasBlendState { get; init; }
    public required D3D11_RENDER_TARGET_BLEND_DESC  Blend         { get; init; }

    public bool IsBlending => HasBlendState && Blend.BlendEnable;

    public static SceneDrawState From(PipelineStateShadow pipeline, nint pixelShader)
    {
        return new SceneDrawState
        {
            VertexShader  = pipeline.VertexShader,
            PixelShader   = pixelShader,
            HasBlendState = TryReadBlendDesc(pipeline.BlendState, out D3D11_RENDER_TARGET_BLEND_DESC blend),
            Blend         = blend,
        };
    }

    private static bool TryReadBlendDesc(nint blendState, out D3D11_RENDER_TARGET_BLEND_DESC target)
    {
        target = default;

        // Bot: Nothing bound is the D3D default, which does not blend.
        if (blendState == 0) return false;

        D3D11_BLEND_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc(blendState).fnptr!(blendState, &desc);

        target = desc.RenderTarget._0;
        return true;
    }
}
