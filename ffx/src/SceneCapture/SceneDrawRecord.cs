namespace FfxUe5;

// Bot: Everything one captured draw tells UE5: where its vertices sit in the stream-output buffer
// and the material identity they render with.
internal sealed record SceneDrawRecord
{
    public required uint             VertexCount  { get; init; }
    public required uint             ByteOffset   { get; init; }
    public required int              TextureId    { get; init; }
    public required SceneEffectDraw  Effect       { get; init; }

    // Bot: Its soft-particle block (scale, contrast, enabled), or null when it has none.
    public required float[]?         SoftParticle { get; init; }

    // Bot: Samples UE5's snapshot of the frame in place of FFX's own frozen backbuffer.
    public required bool             SamplesFrozenFrame { get; init; }

    // Bot: The held frame FFX bound as the artwork (a refraction or distortion), None for art; UE5 supplies its own
    // copy of that frame.
    public required HeldFrame        FrameCopySource { get; init; }

    // Bot: Drawn over the painted-out screen rather than into the frame that was frozen.
    public required bool             IsTransitionLayer { get; init; }

    // Bot: Drawn in FFX's distortion layer, over the frame FFX held for it.
    public required bool             IsDistortionLayer { get; init; }

    // Bot: Drawn in FFX's transparent pass, after the copies FFX makes of the frame before it.
    public required bool             IsTransparentLayer { get; init; }

    // Bot: Which run of its layer kind's draws this frame (FrameLayerMarkers.CurrentRun).
    public required byte             LayerRun { get; init; }

    // Bot: The shading model's own cb0 blocks (EffectShadingConstants), or null when it needs none.
    public required float[]?         EffectConstants { get; init; }

    // Bot: The fp entry it belongs to, where FFX has that one on an actor's bone, so UE5 can keep it on the body it shows.
    public required int?             EntryOnBone { get; init; }

    public required nint             RenderTarget { get; init; } // pointer identity only

    public uint FirstVertex => ByteOffset / CanonicalVertex.StrideBytes;
}
