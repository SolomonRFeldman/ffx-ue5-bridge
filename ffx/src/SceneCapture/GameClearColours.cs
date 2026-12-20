using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

internal readonly record struct ClearColour(float R, float G, float B, float A)
{
    public static readonly ClearColour Transparent = new(0, 0, 0, 0);
}

// Bot: The colour the game last cleared each render target to. A room's clear colour is part of its look: its sky fades
// out over it at the horizon (Besaid's is a pale blue).
internal sealed unsafe class GameClearColours
{
    private readonly FhLogger _logger;
    private readonly Dictionary<nint, ClearColour> _colourByRenderTargetView = new();

    private CachedCall<FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_ClearRenderTargetView>? _clearRenderTargetView;

    public GameClearColours(FhLogger logger) => _logger = logger;

    public void Install(FhModule owner, ID3D11DeviceContext* deviceContext)
    {
        if (_clearRenderTargetView != null || deviceContext == null) return;

        nint context = (nint)deviceContext;
        _clearRenderTargetView = new(() =>
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView((ID3D11DeviceContext*)context));
        if (!_clearRenderTargetView.Hook(owner, h_clear_render_target_view))
            _logger.Warning("[clear-colours] could not hook ClearRenderTargetView; the scene mirror clears to transparent");
    }

    public ClearColour Of(nint renderTargetView) =>
        _colourByRenderTargetView.TryGetValue(renderTargetView, out ClearColour colour) ? colour : ClearColour.Transparent;

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_clear_render_target_view(
        ID3D11DeviceContext* deviceContext, ID3D11RenderTargetView* renderTargetView, float* colour)
    {
        _colourByRenderTargetView[(nint)renderTargetView] = new ClearColour(colour[0], colour[1], colour[2], colour[3]);

        _clearRenderTargetView!.Next(deviceContext, renderTargetView, colour);
    }
}
