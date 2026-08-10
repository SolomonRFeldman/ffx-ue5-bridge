using System;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;
using FhCall = Fahrenheit.FhCall;

namespace FfxUe5;

internal enum DrawKind { Indexed, NonIndexed }

// A draw the game just issued, in the form needed to issue it a second time.
internal readonly record struct MirroredDraw(DrawKind Kind, uint Count, uint Start, int BaseVertex);

// Re-issues a qualifying UI draw call into UiMirrorRenderTarget instead of the real backbuffer,
// so UE5 displays the game's own real pixel output without reimplementing any shader.
internal sealed unsafe class UiMirrorRenderer
{
    private const uint ClearDepthAndStencil = 3;

    private readonly FhLogger _logger;
    private readonly UiDrawFilter _filter;
    private readonly UiMirrorRenderTarget _target;
    private readonly UiLayerBlendStateCache _blendStates;

    private bool _clearedThisFrame;
    private bool _iggyDepthClearedThisFrame;
    private bool _isDrawing;
    private ulong _errorCount;

    public UiMirrorRenderer(FhLogger logger, UiDrawFilter filter)
    {
        _logger      = logger;
        _filter      = filter;
        _target      = new UiMirrorRenderTarget(logger);
        _blendStates = new UiLayerBlendStateCache(logger);
    }

    public void OnDrawIndexed(UiDrawIndexedEventArgs e) =>
        Mirror(e.DeviceContext, e.BoundPixelShader,
               new MirroredDraw(DrawKind.Indexed, e.IndexCount, e.StartIndexLocation, e.BaseVertexLocation));

    // Iggy composites an offscreen surface back into its target through FUN_00A36090, unindexed.
    public void OnDraw(DrawEventArgs e) =>
        Mirror(e.DeviceContext, e.BoundPixelShader,
               new MirroredDraw(DrawKind.NonIndexed, e.VertexCount, e.StartVertexLocation, 0));

    private void Mirror(nint context, nint pixelShader, in MirroredDraw draw)
    {
        // Reissuing goes through the hooked vtable entry, so the replay arrives back here mid-draw.
        if (_isDrawing) return;

        var deviceContext = (ID3D11DeviceContext*)context;
        if (!_filter.ShouldMirror(deviceContext, pixelShader, out IggyDraw iggy)) return;

        if (iggy == IggyDraw.MainTarget) ClearIggyDepthOnce(deviceContext);

        _isDrawing = true;
        try
        {
            MirrorDraw(deviceContext, draw);
        }
        catch (Exception ex)
        {
            _errorCount++;
            if (_errorCount <= 5) _logger.Warning($"[ui-mirror] draw failed: {ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            _isDrawing = false;
        }
    }

    // Published every frame, including empty ones: skipping the publish leaves the previous frame's
    // UI in the shared texture.
    public void Publish(ID3D11DeviceContext* deviceContext)
    {
        if (deviceContext == null || !_target.EnsureCreated(deviceContext)) return;

        ClearTargetOnce(deviceContext);
        _target.Publish(deviceContext);

        _clearedThisFrame          = false;
        _iggyDepthClearedThisFrame = false;
    }

    // Reissues the draw with the game's colour blending intact; only alpha is varied.
    private void MirrorDraw(ID3D11DeviceContext* deviceContext, in MirroredDraw draw)
    {
        if (!_target.EnsureCreated(deviceContext)) return;

        ClearTargetOnce(deviceContext);

        using var borrowed = MirrorDrawScope.Capture(deviceContext);

        borrowed.BindMirror(_target.RenderTargetView, _target.DepthStencilView,
                            _blendStates.GetOrCreate(_target.Device, borrowed.GameBlendState));
        Reissue(deviceContext, draw);
    }

    private static void Reissue(ID3D11DeviceContext* deviceContext, in MirroredDraw draw)
    {
        if (draw.Kind == DrawKind.Indexed)
            FhCall.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
                .fnptr!(deviceContext, draw.Count, draw.Start, draw.BaseVertex);
        else
            FhCall.D3D11_ID3D11DeviceContext_Draw(deviceContext)
                .fnptr!(deviceContext, draw.Count, draw.Start);
    }

    private void ClearTargetOnce(ID3D11DeviceContext* deviceContext)
    {
        if (_clearedThisFrame) return;

        float* clearColor = stackalloc float[4];
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView(deviceContext)
            .fnptr!(deviceContext, _target.RenderTargetView, clearColor);
        ClearDepth(deviceContext);

        _clearedThisFrame = true;
    }

    // GDraw clears its depth buffer once per Iggy frame before drawing (FUN_00A3A820), so Iggy is
    // never depth-tested against the accumulator UI already mirrored beneath it.
    private void ClearIggyDepthOnce(ID3D11DeviceContext* deviceContext)
    {
        if (_iggyDepthClearedThisFrame || !_target.EnsureCreated(deviceContext)) return;

        ClearDepth(deviceContext);
        _iggyDepthClearedThisFrame = true;
    }

    private void ClearDepth(ID3D11DeviceContext* deviceContext)
    {
        if (_target.DepthStencilView == null) return;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
            .fnptr!(deviceContext, _target.DepthStencilView, ClearDepthAndStencil, 1.0f, 0);
    }
}
