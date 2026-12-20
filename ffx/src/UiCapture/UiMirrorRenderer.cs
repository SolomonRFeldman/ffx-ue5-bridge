using System;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using FhCall = Fahrenheit.FhCall;

namespace FfxUe5;

internal enum DrawKind { Indexed, NonIndexed }

// Bot: A draw the game just issued, in the form needed to issue it a second time.
internal readonly record struct MirroredDraw(DrawKind Kind, uint Count, uint Start, int BaseVertex);

// Bot: Re-issues each draw of a mirrored frame layer into that layer's own UiMirrorRenderTarget entry instead of the real
// backbuffer, so UE5 displays the game's own real pixel output without reimplementing any shader.
internal sealed unsafe class UiMirrorRenderer
{
    private readonly FhLogger _logger;
    private readonly FrameLayerTrack _layers;
    private readonly UiMirrorRenderTarget _targets;
    private readonly CoverageBlendStateCache _blendStates;

    private bool _isDrawing;
    private ulong _errorCount;

    public UiMirrorRenderer(FhLogger logger, FrameLayerTrack layers, UiMirrorRenderTarget targets)
    {
        _logger      = logger;
        _layers      = layers;
        _targets     = targets;
        _blendStates = new CoverageBlendStateCache(logger);
    }

    public void OnDrawIndexed(DrawIndexedEventArgs e) =>
        Mirror(e.DeviceContext, e.BoundPixelShader,
               new MirroredDraw(DrawKind.Indexed, e.IndexCount, e.StartIndexLocation, e.BaseVertexLocation));

    // Bot: Iggy composites an offscreen surface back into its target through FUN_00A36090, unindexed.
    public void OnDraw(DrawEventArgs e) =>
        Mirror(e.DeviceContext, e.BoundPixelShader,
               new MirroredDraw(DrawKind.NonIndexed, e.VertexCount, e.StartVertexLocation, 0));

    private void Mirror(nint context, nint pixelShader, in MirroredDraw draw)
    {
        // Bot: Reissuing goes through the hooked vtable entry, so the replay arrives back here mid-draw.
        if (_isDrawing) return;

        var deviceContext = (ID3D11DeviceContext*)context;
        int entry = _layers.OnDraw(deviceContext, pixelShader);
        if (entry == FrameLayerTrack.NoTexture) return;

        _isDrawing = true;
        try
        {
            MirrorDraw(deviceContext, entry, draw);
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

    // Bot: Reissues the draw with the game's colour blending intact; only alpha is varied.
    private void MirrorDraw(ID3D11DeviceContext* deviceContext, int entry, in MirroredDraw draw)
    {
        using var borrowed = MirrorDrawScope.Capture(deviceContext);

        borrowed.BindMirror(_targets.RenderTargetView(entry), _targets.DepthStencilView,
                            _blendStates.GetOrCreate(_targets.Device, borrowed.GameBlendState));
        Reissue(deviceContext, draw);
    }

    private static void Reissue(ID3D11DeviceContext* deviceContext, in MirroredDraw draw)
    {
        if (draw.Kind == DrawKind.Indexed)
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
                .fnptr!(deviceContext, draw.Count, draw.Start, draw.BaseVertex);
        else
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_Draw(deviceContext)
                .fnptr!(deviceContext, draw.Count, draw.Start);
    }
}
