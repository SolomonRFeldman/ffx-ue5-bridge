using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Produces (and caches) a variant of a blend state whose alpha blend equation is forced to
// MAX(new, existing), so mirrored draws never let a later element erase an earlier one's alpha.
internal sealed unsafe class AlphaMaxBlendStateCache
{
    private const byte ColorWriteEnableAll = 0x0F;

    private readonly FhLogger _logger;
    private readonly Dictionary<nint, nint> _cache = new();

    public AlphaMaxBlendStateCache(FhLogger logger) => _logger = logger;

    public ID3D11BlendState* GetOrCreate(ID3D11Device* device, ID3D11BlendState* originalBlendState)
    {
        nint key = (nint)originalBlendState;
        if (_cache.TryGetValue(key, out nint cachedBlendState))
            return (ID3D11BlendState*)cachedBlendState;

        D3D11_BLEND_DESC desc = originalBlendState != null
            ? ReadBlendDesc(originalBlendState)
            : DefaultBlendDesc();
        ForceAlphaBlendToMax(ref desc);

        nint newBlendState = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBlendState(device).fnptr!(device, &desc, &newBlendState);
        if (hr != HRESULT.S_OK || newBlendState == 0)
        {
            _logger.Warning($"[ui-mirror] CreateBlendState (alpha-max variant) failed: 0x{(uint)hr:X8}");
            _cache[key] = key;
            return originalBlendState;
        }

        _cache[key] = newBlendState;
        return (ID3D11BlendState*)newBlendState;
    }

    private static D3D11_BLEND_DESC ReadBlendDesc(ID3D11BlendState* blendState)
    {
        D3D11_BLEND_DESC desc = default;
        FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc((nint)blendState).fnptr!((nint)blendState, &desc);
        return desc;
    }

    private static D3D11_BLEND_DESC DefaultBlendDesc()
    {
        D3D11_BLEND_DESC desc = default;
        desc.AlphaToCoverageEnable = false;
        desc.IndependentBlendEnable = false;
        desc.RenderTarget.AsSpan()[0] = new D3D11_RENDER_TARGET_BLEND_DESC
        {
            BlendEnable           = false,
            SrcBlend              = D3D11_BLEND.D3D11_BLEND_ONE,
            DestBlend             = D3D11_BLEND.D3D11_BLEND_ZERO,
            BlendOp               = D3D11_BLEND_OP.D3D11_BLEND_OP_ADD,
            SrcBlendAlpha         = D3D11_BLEND.D3D11_BLEND_ONE,
            DestBlendAlpha        = D3D11_BLEND.D3D11_BLEND_ZERO,
            BlendOpAlpha          = D3D11_BLEND_OP.D3D11_BLEND_OP_ADD,
            RenderTargetWriteMask = ColorWriteEnableAll,
        };
        return desc;
    }

    private static void ForceAlphaBlendToMax(ref D3D11_BLEND_DESC desc)
    {
        ref D3D11_RENDER_TARGET_BLEND_DESC rt0 = ref desc.RenderTarget.AsSpan()[0];
        rt0.BlendEnable    = true;
        rt0.SrcBlendAlpha  = D3D11_BLEND.D3D11_BLEND_ONE;
        rt0.DestBlendAlpha = D3D11_BLEND.D3D11_BLEND_ONE;
        rt0.BlendOpAlpha   = D3D11_BLEND_OP.D3D11_BLEND_OP_MAX;
    }
}
