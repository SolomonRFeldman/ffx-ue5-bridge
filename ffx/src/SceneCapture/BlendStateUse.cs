using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: What a draw does to its target. Dest is what it keeps of it: zero for one that replaces it, as an unblended one
// does. One that writes no colour is no surface: Besaid's sea first writes only alpha, a mask its refraction reads.
// CutsOut is one that alpha to coverage cuts out by its alpha.
internal readonly record struct TargetBlend(D3D11_BLEND Dest, bool WritesColour, bool CutsOut);

// Bot: How each blend state mixes a draw with what is behind it. Draw thread.
internal sealed unsafe class BlendStateUse
{
    private const byte ColourChannels = 0x07;

    private readonly Dictionary<nint, TargetBlend> _targetBlendByState = new();

    public bool Blends(nint blendState) => TargetBlendOf(blendState).Dest != D3D11_BLEND.D3D11_BLEND_ZERO;

    public bool CutsOut(nint blendState) => TargetBlendOf(blendState).CutsOut;

    public TargetBlend TargetBlendOf(nint blendState)
    {
        if (blendState == 0) return new TargetBlend(D3D11_BLEND.D3D11_BLEND_ZERO, WritesColour: true, CutsOut: false);
        if (_targetBlendByState.TryGetValue(blendState, out TargetBlend targetBlend)) return targetBlend;

        D3D11_BLEND_DESC desc = default;
        FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc(blendState).fnptr!(blendState, &desc);
        D3D11_RENDER_TARGET_BLEND_DESC rt0 = desc.RenderTarget.AsSpan()[0];
        targetBlend = new TargetBlend(
            rt0.BlendEnable ? rt0.DestBlend : D3D11_BLEND.D3D11_BLEND_ZERO,
            WritesColour: (rt0.RenderTargetWriteMask & ColourChannels) != 0,
            CutsOut: desc.AlphaToCoverageEnable);

        // Bot: Held so D3D can't recycle the address for a state of another desc while it keys the cache.
        FfxD3D11Calls.ComAddRef(blendState).fnptr!(blendState);
        _targetBlendByState[blendState] = targetBlend;
        return targetBlend;
    }
}
