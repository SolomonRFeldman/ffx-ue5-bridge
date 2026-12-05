using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Render thread. Follows FFX's draws through its layers as the markers name them, builds the frame's layer list,
// hands each mirrored layer its own pool entry, and publishes the list with the frame.
internal sealed unsafe class FrameLayerTrack : IMirrorFrameLayer
{
    public const int TextureCount = 4;
    public const int NoTexture    = FrameLayer.NoTexture;

    private readonly FhLogger _logger;
    private readonly MirroredDrawRule _rule;
    private readonly UiMirrorRenderTarget _targets;
    private readonly FrameLayerList _layers = new();
    private readonly FrameLayerChannel _channel = new();

    private bool _inImGuiOverlay;
    private bool _overflowed;
    private int  _lastPayload = -1;
    private int  _texturesUsed;
    private int  _lastTexture = NoTexture;
    private bool _denied;
    private int  _overfullFrames;

    public FrameLayerTrack(FhLogger logger, MirroredDrawRule rule, UiMirrorRenderTarget targets)
    {
        _logger  = logger;
        _rule    = rule;
        _targets = targets;
        _channel.Open(logger);
        MirrorFrame.AddLayer(this);
    }

    // Bot: Fahrenheit's ImGui overlay draws after FFX's frame, before Present; all of it is FFX-side interface.
    public void BeginImGuiOverlay() => _inImGuiOverlay = true;

    public void EndImGuiOverlay() => _inImGuiOverlay = false;

    // Bot: The pool entry this draw goes into, or NoTexture when it isn't mirrored.
    public int OnDraw(ID3D11DeviceContext* deviceContext, nint pixelShader)
    {
        if (MirrorDrawScope.IsBorrowed) return NoTexture;

        FrameLayerKind kind = _inImGuiOverlay ? FrameLayerKind.Overlay : FrameLayerMarkers.CurrentKind;

        if (kind == FrameLayerKind.None) return NoTexture;

        if (FrameLayerMarkers.CarriesPayload(kind))
        {
            OpenPayloadLayer(kind, FrameLayerMarkers.CurrentPayload);
            return NoTexture;
        }

        if (_inImGuiOverlay || _rule.Mirrors(kind, deviceContext, pixelShader)) return MirroredTextureFor(deviceContext, kind);

        if (IsDrawnByUe5(kind)) OpenLayer(kind);
        return NoTexture;
    }

    public void Finish(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        _channel.Publish(frameId, MirrorFrame.SceneEntry, MirrorFrame.SceneTransparentDrawn, MirrorFrame.ScreenWidth,
            MirrorFrame.ScreenHeight, MirrorFrame.ScreenGeneration, _layers);
        Reset();
    }

    public void Abandon() => Reset();

    // Bot: An unmirrored scene layer is where UE5's world shows. Title-like rooms have none: their unmirrored scene
    // draws (screen filters over the backdrop) stay FFX's. UE5 draws the effects of the transparent pass and the
    // distortions in their layers' places.
    private static bool IsDrawnByUe5(FrameLayerKind kind) =>
        kind is FrameLayerKind.Snapshot or FrameLayerKind.Transparent or FrameLayerKind.Distortion
        || (kind == FrameLayerKind.Scene && !FfxUiRooms.UiScreenActive);

    private void OpenLayer(FrameLayerKind kind)
    {
        if (_layers.Count > 0 && _layers.Last.Kind == kind && _layers.Last.Run == FrameLayerMarkers.CurrentRun) return;
        Open(kind, default);
    }

    // Bot: Each marker that carries a payload opens one layer, however many draws follow it.
    private void OpenPayloadLayer(FrameLayerKind kind, int payload)
    {
        if (payload == _lastPayload) return;
        _lastPayload = payload;
        Open(kind, FrameLayerMarkers.PayloadAt(payload));
    }

    private void Open(FrameLayerKind kind, in LayerPayload payload)
    {
        if (_layers.TryOpen(kind, FrameLayerMarkers.CurrentRun, payload)) return;
        NoteOverflow();
    }

    // Bot: A mirrored layer opens only with a texture of its own, so a scene layer without one always means UE5's world.
    // A mirrored backdrop takes a texture per Scene run, as UE5 draws each run's effects over its own run's layer.
    private int MirroredTextureFor(ID3D11DeviceContext* deviceContext, FrameLayerKind kind)
    {
        if (_layers.Count > 0 && _layers.Last.Kind == kind && _layers.Last.Texture != NoTexture
            && (kind != FrameLayerKind.Scene || _layers.Last.Run == FrameLayerMarkers.CurrentRun))
        {
            return _layers.Last.Texture;
        }
        if (_denied || !MirrorFrame.TryGetFrame(out uint frameId)) return NoTexture;
        if (_texturesUsed == TextureCount) return JoinLastTexture();
        if (!_layers.TryOpen(kind, FrameLayerMarkers.CurrentRun, default)) return JoinLastTexture();

        int entry = _targets.Take(deviceContext, frameId);
        if (entry == MirrorTexturePool.NoEntry)
        {
            _denied = true;
            MirrorFrame.MarkIncomplete();
            return NoTexture;
        }

        _texturesUsed++;
        _lastTexture = entry;
        _layers.Last.Texture = (sbyte)entry;
        return entry;
    }

    // Bot: The draw goes into the last texture handed out, which UE5 still draws once, at its own layer's place.
    private int JoinLastTexture()
    {
        NoteOverflow();
        return _lastTexture;
    }

    private void NoteOverflow()
    {
        if (_overflowed) return;
        _overflowed = true;

        if (++_overfullFrames % 300 == 1)
            _logger.Warning($"[frame-layers] a frame overflows its {TextureCount} textures or {FrameLayerList.Capacity} layers; the rest join the last ({_overfullFrames} frames so far)");
    }

    private void Reset()
    {
        FrameLayerMarkers.BeginFrame();
        _layers.Clear();
        _texturesUsed = 0;
        _lastTexture  = NoTexture;
        _denied       = false;
        _lastPayload  = -1;
        _overflowed   = false;
    }
}
