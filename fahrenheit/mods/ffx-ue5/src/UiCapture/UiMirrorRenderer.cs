using System;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;
using FhCall = Fahrenheit.FhCall;

namespace FfxUe5;

// Re-issues a qualifying UI draw call into UiMirrorRenderTarget instead of the real backbuffer,
// so UE5 displays the game's own real pixel output without reimplementing any shader.
internal sealed unsafe class UiMirrorRenderer
{
    private readonly FhLogger _logger;
    private readonly UiMirrorRenderTarget _target;
    private readonly AlphaMaxBlendStateCache _blendStates;

    private ID3D11DeviceContext* _lastDrawContext;
    private bool _clearedThisFrame;
    private ulong _errorCount;

    public UiMirrorRenderer(FhLogger logger)
    {
        _logger      = logger;
        _target      = new UiMirrorRenderTarget(logger);
        _blendStates = new AlphaMaxBlendStateCache(logger);
    }

    public bool IsDrawing { get; private set; }

    public void Draw(UiDrawIndexedEventArgs e)
    {
        IsDrawing = true;
        try
        {
            DrawCore(e);
        }
        catch (Exception ex)
        {
            _errorCount++;
            if (_errorCount <= 5) _logger.Warning($"[ui-mirror] draw failed: {ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            IsDrawing = false;
        }
    }

    public void EndFrame()
    {
        if (_clearedThisFrame && _lastDrawContext != null) _target.Publish(_lastDrawContext);
        _clearedThisFrame = false;
    }

    private void DrawCore(UiDrawIndexedEventArgs e)
    {
        var deviceContext = (ID3D11DeviceContext*)e.DeviceContext;
        if (!_target.EnsureCreated(deviceContext)) return;

        _lastDrawContext = deviceContext;
        ClearTargetOnce(deviceContext);

        ID3D11RenderTargetView* savedRtv = null;
        ID3D11DepthStencilView* savedDsv = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetRenderTargets(deviceContext).fnptr!(deviceContext, 1, &savedRtv, &savedDsv);

        ID3D11BlendState* savedBlendState = null;
        float* savedBlendFactor = stackalloc float[4];
        uint savedSampleMask = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetBlendState(deviceContext)
            .fnptr!(deviceContext, (nint*)&savedBlendState, savedBlendFactor, &savedSampleMask);

        ID3D11BlendState* alphaMaxBlendState = _blendStates.GetOrCreate(_target.Device, savedBlendState);

        ID3D11RenderTargetView* mirrorRtv = _target.RenderTargetView;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(deviceContext).fnptr!(deviceContext, 1, &mirrorRtv, null);
        if (alphaMaxBlendState != null)
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetBlendState(deviceContext)
                .fnptr!(deviceContext, (nint)alphaMaxBlendState, savedBlendFactor, savedSampleMask);

        FhCall.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
            .fnptr!(deviceContext, e.IndexCount, e.StartIndexLocation, e.BaseVertexLocation);

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(deviceContext).fnptr!(deviceContext, 1, &savedRtv, savedDsv);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetBlendState(deviceContext)
            .fnptr!(deviceContext, (nint)savedBlendState, savedBlendFactor, savedSampleMask);

        if (savedRtv != null) FfxD3D11Calls.ComRelease((nint)savedRtv).fnptr!((nint)savedRtv);
        if (savedDsv != null) FfxD3D11Calls.ComRelease((nint)savedDsv).fnptr!((nint)savedDsv);
        if (savedBlendState != null) FfxD3D11Calls.ComRelease((nint)savedBlendState).fnptr!((nint)savedBlendState);
    }

    private void ClearTargetOnce(ID3D11DeviceContext* deviceContext)
    {
        if (_clearedThisFrame) return;

        float* clearColor = stackalloc float[4];
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView(deviceContext).fnptr!(deviceContext, _target.RenderTargetView, clearColor);
        _clearedThisFrame = true;
    }
}
