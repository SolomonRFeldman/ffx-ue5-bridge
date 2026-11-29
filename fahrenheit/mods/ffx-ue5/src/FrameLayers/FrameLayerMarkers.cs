using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: A full-screen colour as FFX set it up: a fade's quad (FUN_00697490), the black veil the battle swirl draws
// under its glass, Blendframe's weight in A, or the lift Brightness adds.
internal readonly record struct LayerColour(float R, float G, float B, float A, uint Blend);

// Bot: The frames FFX's screen filters and frame-copy effects read and write: the frame being drawn (rt+0x8c), the ones
// the renderer holds across frames (rt+0x1232c, rt+0xa8, and rt+0xac, the frame before the transparent pass) and Blur's
// accumulate buffer. Values cross to UE5 (EFFXHeldFrame).
internal enum HeldFrame : byte
{
    None       = 0,
    Live       = 1,
    HeldA      = 2,
    HeldB      = 3,
    Accumulate = 4,
    HeldC      = 5,
}

// Bot: How a blend samples its held frame: Scale and Bias map FFX's quad texcoords (y up) to the held frame's, as Blur
// zooms its trail; the held frame's alpha is raised to AlphaFloor before the colour scales it.
internal readonly record struct HeldFrameSampling(float ScaleX, float ScaleY, float BiasX, float BiasY, float AlphaFloor)
{
    public static readonly HeldFrameSampling Whole = new(1.0f, 1.0f, 0.0f, 0.0f, 1.0f);
}

// Bot: What a layer's draws were set up with: the colour it paints, and the frames it reads and writes.
internal readonly record struct LayerPayload(
    LayerColour Colour, HeldFrame Source, HeldFrame Destination, HeldFrameSampling Sampling)
{
    public LayerPayload(LayerColour colour) : this(colour, HeldFrame.None, HeldFrame.None, HeldFrameSampling.Whole) { }
}

// Bot: Carries the layer from FFX's game thread, which records the frame, to its render thread, which replays it.
// The tagger records a marker command (Phyre kind 0x2c) wherever the layer changes; the replay runs it in place,
// right between the draws, so the render thread reads the layer of the draw it is about to issue from Current.
internal static unsafe class FrameLayerMarkers
{
    public const int NoMarker = -1;

    // Bot: The game thread records at most about a frame ahead of the replay; a frame holds a handful of payloads.
    private const int PayloadCapacity = 256;

    private static readonly LayerPayload[] _payloads = new LayerPayload[PayloadCapacity];
    private static int _nextPayload;

    private static int _current;

    // Bot: Render thread. A kind's draws can come in several runs in one frame (the transparent pass around a fade it
    // draws); the layer and its draws both carry the run, so UE5 draws each run at its own layer.
    private static readonly byte[] _runsOfKind = new byte[256];
    private static FrameLayerKind _runKind;

    // Bot: Render thread.
    public static FrameLayerKind CurrentKind => (FrameLayerKind)(_current & 0xFF);

    // Bot: Render thread; which run of its kind the current marker opened this frame, from 1.
    public static byte CurrentRun => _runsOfKind[(byte)CurrentKind];

    // Bot: Render thread, as the frame's layer list is published.
    public static void BeginFrame()
    {
        System.Array.Clear(_runsOfKind);
        _runKind = FrameLayerKind.None;
    }

    // Bot: Render thread; the payload the current marker was recorded with, for the layers that carry one.
    public static int CurrentPayload => _current >> 8;

    public static LayerPayload PayloadAt(int index) => _payloads[index % PayloadCapacity];

    public static nint Callback => (nint)(delegate* unmanaged[Cdecl]<nint*, void>)&OnMarker;

    public static int Encode(FrameLayerKind kind) => (byte)kind;

    public static FrameLayerKind KindOf(int marker) => (FrameLayerKind)(marker & 0xFF);

    public static bool CarriesPayload(FrameLayerKind kind) =>
        kind is FrameLayerKind.Fade or FrameLayerKind.Transition or FrameLayerKind.Blend or FrameLayerKind.Hold
            or FrameLayerKind.Brightness;

    // Bot: Game thread.
    public static int EncodeWithPayload(FrameLayerKind kind, in LayerPayload payload)
    {
        int index = _nextPayload++ & 0x7FFFFF;
        _payloads[index % PayloadCapacity] = payload;
        return (index << 8) | (byte)kind;
    }

    // Bot: Phyre's replay calls kind-0x2c commands as cb(&{d3dContext, cmd+0xc}); it must leave D3D state alone.
    [UnmanagedCallersOnly(CallConvs = [ typeof(CallConvCdecl) ])]
    private static void OnMarker(nint* context)
    {
        _current = (int)context[1];
        if (CurrentKind == _runKind) return;

        _runKind = CurrentKind;
        _runsOfKind[(byte)_runKind]++;
    }
}
