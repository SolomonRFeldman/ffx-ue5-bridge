using System;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;
using FhCall = Fahrenheit.FhCall;

namespace FfxUe5;

internal enum DrawKind { Indexed, NonIndexed }

// A draw the game just issued, in the form needed to issue it a second time.
internal readonly record struct MirroredDraw(DrawKind Kind, uint Count, uint Start, int BaseVertex);

// Re-issues a qualifying UI draw call into a UiMirrorRenderTarget instead of the real backbuffer, so
// UE5 displays the game's own real pixel output without reimplementing any shader.
internal sealed unsafe class UiMirrorRenderer
{
    private const string UnderFadeSharedName = "FFX_UE5_UIMirrorUnderFade";
    private const string OverFadeSharedName  = "FFX_UE5_UIMirrorOverFade";

    private readonly FhLogger _logger;
    private readonly UiDrawFilter _filter;
    private readonly UiMirrorRenderTarget _underFadeTarget;
    private readonly UiMirrorRenderTarget _overFadeTarget;
    private readonly UiLayerBlendStateCache _blendStates;

    private bool _isDrawing;
    private ulong _errorCount;

    public UiMirrorRenderer(FhLogger logger, UiDrawFilter filter)
    {
        _logger          = logger;
        _filter          = filter;
        _underFadeTarget = new UiMirrorRenderTarget(logger, UnderFadeSharedName);
        _overFadeTarget  = new UiMirrorRenderTarget(logger, OverFadeSharedName);
        _blendStates     = new UiLayerBlendStateCache(logger);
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
        if (!_filter.ShouldMirror(deviceContext, pixelShader)) return;

        UiMirrorRenderTarget target = _filter.OverFade ? _overFadeTarget : _underFadeTarget;

        _isDrawing = true;
        try
        {
            MirrorDraw(deviceContext, target, draw);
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
        if (deviceContext == null) return;

        PublishTarget(deviceContext, _underFadeTarget);
        PublishTarget(deviceContext, _overFadeTarget);
    }

    private static void PublishTarget(ID3D11DeviceContext* deviceContext, UiMirrorRenderTarget target)
    {
        if (!target.EnsureCreated(deviceContext)) return;

        target.ClearOnce(deviceContext);
        target.Publish(deviceContext);
    }

    // Reissues the draw with the game's colour blending intact; only alpha is varied.
    private void MirrorDraw(ID3D11DeviceContext* deviceContext, UiMirrorRenderTarget target, in MirroredDraw draw)
    {
        if (!target.EnsureCreated(deviceContext)) return;

        target.ClearOnce(deviceContext);

        using var borrowed = MirrorDrawScope.Capture(deviceContext);

        borrowed.BindMirror(target.RenderTargetView, target.DepthStencilView,
                            _blendStates.GetOrCreate(target.Device, borrowed.GameBlendState));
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
}
