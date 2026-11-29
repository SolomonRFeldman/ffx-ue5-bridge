using System;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using FhCall = Fahrenheit.FhCall;

namespace FfxUe5;

internal enum DrawKind { Indexed, NonIndexed }

// A draw the game just issued, in the form needed to issue it a second time.
internal readonly record struct MirroredDraw(DrawKind Kind, uint Count, uint Start, int BaseVertex);

// Re-issues each draw of a mirrored frame layer into that layer's own UiMirrorRenderTarget instead of the real
// backbuffer, so UE5 displays the game's own real pixel output without reimplementing any shader.
internal sealed unsafe class UiMirrorRenderer
{
    private const string LayerSharedNameBase = "FFX_UE5_FrameLayer";

    private readonly FhLogger _logger;
    private readonly FrameLayerTrack _layers;
    private readonly UiMirrorRenderTarget[] _targets = new UiMirrorRenderTarget[FrameLayerTrack.TextureCount];
    private readonly UiLayerBlendStateCache _blendStates;

    private bool _isDrawing;
    private ulong _errorCount;

    public UiMirrorRenderer(FhLogger logger, FrameLayerTrack layers)
    {
        _logger      = logger;
        _layers      = layers;
        _blendStates = new UiLayerBlendStateCache(logger);

        for (int texture = 0; texture < _targets.Length; texture++)
            _targets[texture] = new UiMirrorRenderTarget(logger, $"{LayerSharedNameBase}{texture}_");
    }

    public void OnDrawIndexed(DrawIndexedEventArgs e) =>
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
        int texture = _layers.OnDraw(deviceContext, pixelShader);
        if (texture == FrameLayerTrack.NoTexture) return;

        _isDrawing = true;
        try
        {
            MirrorDraw(deviceContext, _targets[texture], draw);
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

    // Bot: All at the first mirrored draw, so UE5 has every layer's ring open before FFX first stacks that many.
    private bool EnsureTargetsCreated(ID3D11DeviceContext* deviceContext)
    {
        foreach (UiMirrorRenderTarget target in _targets)
            if (!target.EnsureCreated(deviceContext)) return false;

        return true;
    }

    // Reissues the draw with the game's colour blending intact; only alpha is varied.
    private void MirrorDraw(ID3D11DeviceContext* deviceContext, UiMirrorRenderTarget target, in MirroredDraw draw)
    {
        if (!EnsureTargetsCreated(deviceContext)) return;
        if (!MirrorFrame.TryGetSlot(out int slot)) return;

        target.ClearOnce(deviceContext, slot);

        using var borrowed = MirrorDrawScope.Capture(deviceContext);

        borrowed.BindMirror(target.RenderTargetView(slot), target.DepthStencilView,
                            _blendStates.GetOrCreate(target.Device, borrowed.GameBlendState));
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
