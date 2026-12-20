namespace FfxUe5;

// Bot: One layer of a frame: which kind, the mirror texture its draws went into (NoTexture when none did), and what
// its draws were set up with (LayerPayload).
internal struct FrameLayer
{
    public const sbyte NoTexture = -1;

    public FrameLayerKind Kind;
    // Bot: Which run of its kind's draws this frame (FrameLayerMarkers.CurrentRun).
    public byte Run;
    public sbyte Texture;
    public LayerColour Colour;
    public HeldFrame Source;
    public HeldFrame Destination;
    public HeldFrameSampling Sampling;
}

// Bot: Render thread. The layers of the frame being drawn, in FFX's draw order; a layer opens at the first draw that
// belongs to it.
internal sealed class FrameLayerList
{
    public const int Capacity = 32;

    private readonly FrameLayer[] _layers = new FrameLayer[Capacity];

    public int Count { get; private set; }

    public ref readonly FrameLayer this[int index] => ref _layers[index];

    // Bot: False when the frame already holds Capacity layers; the draw then joins the last one.
    public bool TryOpen(FrameLayerKind kind, byte run, in LayerPayload payload)
    {
        if (Count == Capacity) return false;

        _layers[Count++] = new FrameLayer { Kind = kind, Run = run, Texture = FrameLayer.NoTexture, Colour = payload.Colour, Source = payload.Source,
            Destination = payload.Destination, Sampling = payload.Sampling };
        return true;
    }

    public ref FrameLayer Last => ref _layers[Count - 1];

    public void Clear() => Count = 0;
}
