using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: A mirror layer that draws into the pool entries its frame takes.
internal unsafe interface IMirrorFrameLayer
{
    void Finish(ID3D11DeviceContext* deviceContext, uint frameId);

    void Abandon();
}

internal enum MirrorFrameEnd { Published, NoStep, DrawnForAnotherFrame, Incomplete }

// Bot: Render thread. The frame being drawn, shared by the scene and UI mirrors so UE5 reads every layer of the frame
// it paired its camera with. Opened at the frame's first mirror draw, closed at its Present, where its fence tells UE5
// the frame's pixels are complete.
internal static unsafe class MirrorFrame
{
    // Bot: How many frames' textures a pool holds at most. UE5 releases one FFX frame at a time and reads a frame about
    // a frame after FFX draws it, so two are in flight; more means UE5 stopped telling FFX which frames it is done with.
    public const int MaxFramesInFlight = 4;

    private static readonly List<IMirrorFrameLayer> _layers = [];

    private static MirrorFrameFence? _fence;
    private static GameScreen? _screen;
    private static bool _open;
    private static bool _stepped;
    private static bool _incomplete;
    private static uint _frameId;

    // Bot: The scene mirror's pool entry this frame, or MirrorTexturePool.NoEntry while it drew nothing.
    public static int SceneEntry { get; private set; } = MirrorTexturePool.NoEntry;

    // Bot: Whether a blended or refraction draw went into the scene entry's transparent textures this frame.
    public static bool SceneTransparentDrawn { get; private set; }

    public static void AddLayer(IMirrorFrameLayer layer) => _layers.Add(layer);

    public static void UseScreen(GameScreen screen) => _screen = screen;

    // Bot: The swap chain's size for the frame, which every layer's textures take.
    public static uint ScreenWidth  => _screen?.Width ?? 0;
    public static uint ScreenHeight => _screen?.Height ?? 0;
    public static ushort ScreenGeneration => _screen?.Generation ?? 0;

    // Bot: Only draws into a target of the screen's size are part of the picture: the scene also renders into offscreen
    // targets (character shadow maps at 4096x4096) with mirrored shaders.
    public static bool IsScreenSized(uint width, uint height) => width == ScreenWidth && height == ScreenHeight;

    public static bool IsPartOfPicture(nint renderTargetView) =>
        ViewedTexture.TryDescribe(renderTargetView, out D3D11_TEXTURE2D_DESC target) && IsScreenSized(target.Width, target.Height);

    // Bot: Every layer requires it, so it exists from FFX's first mirror draw, whichever layer that is.
    public static bool EnsureFenceCreated(FhLogger logger, ID3D11Device* device)
    {
        _fence ??= new MirrorFrameFence(logger);
        return _fence.EnsureCreated(device);
    }

    // Bot: False when no step is behind the frame (FFX's few Presents at boot and loads): it's never published.
    public static bool TryGetFrame(out uint frameId)
    {
        if (!_open)
        {
            _open    = true;
            _stepped = FrameSequence.TryPeekUnpresented(out _frameId);
            _screen?.Read();
        }

        frameId = _frameId;
        return _stepped;
    }

    public static void UseSceneEntry(int entry) => SceneEntry = entry;

    public static void MarkSceneTransparentDrawn() => SceneTransparentDrawn = true;

    // Bot: A layer couldn't get a texture, so the frame would reach UE5 without it.
    public static void MarkIncomplete() => _incomplete = true;

    public static MirrorFrameEnd Close(ID3D11DeviceContext* deviceContext, uint frameId, bool stepped)
    {
        bool drawnForAnotherFrame = _open && _stepped && _frameId != frameId;

        MirrorFrameEnd end = !stepped            ? MirrorFrameEnd.NoStep
                           : drawnForAnotherFrame ? MirrorFrameEnd.DrawnForAnotherFrame
                           : _incomplete          ? MirrorFrameEnd.Incomplete
                           :                        MirrorFrameEnd.Published;

        foreach (IMirrorFrameLayer layer in _layers)
        {
            if (end == MirrorFrameEnd.Published) layer.Finish(deviceContext, frameId);
            else layer.Abandon();
        }

        if (end == MirrorFrameEnd.Published) _fence?.Signal(deviceContext, frameId);
        Reset();
        return end;
    }

    // Bot: A Present before the capture has a device context; nothing is published.
    public static void Abandon()
    {
        foreach (IMirrorFrameLayer layer in _layers) layer.Abandon();
        Reset();
    }

    private static void Reset()
    {
        _open       = false;
        _incomplete = false;
        SceneEntry  = MirrorTexturePool.NoEntry;
        SceneTransparentDrawn = false;
    }
}
