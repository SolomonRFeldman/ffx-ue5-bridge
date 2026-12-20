using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: A variant of the game's blend state that keeps its colour blending and replaces only its alpha.
// FFX writes alpha as ONE/ZERO, correct against its own opaque backbuffer where alpha is never read;
// here alpha is the coverage UE5 composites with, so replacing it would erase what is beneath.
internal sealed unsafe class CoverageBlendStateCache
{
    private readonly FhLogger _logger;
    private readonly bool _additiveKeepsCoverage;
    private readonly Dictionary<nint, nint> _cache = new();

    // Bot: With additiveKeepsCoverage, a draw that adds onto its target leaves the coverage as it was, so what lies
    // beneath still shows through it in full.
    public CoverageBlendStateCache(FhLogger logger, bool additiveKeepsCoverage = false)
    {
        _logger                = logger;
        _additiveKeepsCoverage = additiveKeepsCoverage;
    }

    public ID3D11BlendState* GetOrCreate(ID3D11Device* device, ID3D11BlendState* gameBlendState)
    {
        nint key = (nint)gameBlendState;
        if (_cache.TryGetValue(key, out nint cached)) return (ID3D11BlendState*)cached;

        D3D11_BLEND_DESC desc = gameBlendState != null ? ReadBlendDesc(gameBlendState) : DefaultBlendDesc();
        AccumulateCoverage(ref desc);

        nint variant = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBlendState(device).fnptr!(device, &desc, &variant);
        if (hr != HRESULT.S_OK || variant == 0)
        {
            _logger.Warning($"[ui-layer] could not vary the game's blend state: 0x{(uint)hr:X8}");
            _cache[key] = key;
            return gameBlendState;
        }

        _cache[key] = variant;
        return (ID3D11BlendState*)variant;
    }

    private void AccumulateCoverage(ref D3D11_BLEND_DESC desc)
    {
        ref D3D11_RENDER_TARGET_BLEND_DESC rt0 = ref desc.RenderTarget.AsSpan()[0];
        bool adds = _additiveKeepsCoverage && rt0.BlendEnable && rt0.DestBlend == D3D11_BLEND.D3D11_BLEND_ONE;

        rt0.BlendEnable    = true;
        rt0.SrcBlendAlpha  = adds ? D3D11_BLEND.D3D11_BLEND_ZERO : D3D11_BLEND.D3D11_BLEND_ONE;
        rt0.DestBlendAlpha = adds ? D3D11_BLEND.D3D11_BLEND_ONE  : D3D11_BLEND.D3D11_BLEND_INV_SRC_ALPHA;
        rt0.BlendOpAlpha   = D3D11_BLEND_OP.D3D11_BLEND_OP_ADD;
    }

    private static D3D11_BLEND_DESC ReadBlendDesc(ID3D11BlendState* blendState)
    {
        D3D11_BLEND_DESC desc = default;
        FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc((nint)blendState).fnptr!((nint)blendState, &desc);
        return desc;
    }

    // Bot: Only the colour fields are worth setting: AccumulateCoverage enables blending and replaces
    // every alpha field on the way out.
    private static D3D11_BLEND_DESC DefaultBlendDesc()
    {
        D3D11_BLEND_DESC desc = default;
        desc.RenderTarget.AsSpan()[0] = new D3D11_RENDER_TARGET_BLEND_DESC
        {
            SrcBlend              = D3D11_BLEND.D3D11_BLEND_ONE,
            DestBlend             = D3D11_BLEND.D3D11_BLEND_ZERO,
            BlendOp               = D3D11_BLEND_OP.D3D11_BLEND_OP_ADD,
            RenderTargetWriteMask = 0x0F,
        };
        return desc;
    }
}
