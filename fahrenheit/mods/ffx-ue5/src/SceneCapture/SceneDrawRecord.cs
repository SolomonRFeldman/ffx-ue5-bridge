namespace FfxUe5;

// Bot: Everything one captured draw tells UE5: where its vertices sit in the stream-output buffer
// and the material identity they render with.
internal sealed record SceneDrawRecord
{
    public required uint             VertexCount  { get; init; }
    public required uint             ByteOffset   { get; init; }
    public required int              TextureId    { get; init; }
    public required SceneBlendMode   BlendMode    { get; init; }
    public required FfxMainShader    MainShader   { get; init; }
    public required SceneEffectDraw  Effect       { get; init; }

    // Bot: The draw's own D3D blend equation; Effect.Blend is meaningless without a shading model.
    public required FfxEffectBlend   BlendEquation { get; init; }
    public required bool             HasSoftParticle { get; init; }

    public required int              MaterialSlot { get; init; }
    public required bool             HasAlphaThreshold { get; init; }
    public required bool             AlphaBlending { get; init; }
    public required int              AlphaThresholdComponent { get; init; }
    public required bool             DoubleSided  { get; init; }
    public required bool             Discards     { get; init; }
    public required bool             HasColor     { get; init; }

    // Bot: FFX's own mesh bookkeeping: no animation, no morph, no clone.
    public required bool             StaticGeometry { get; init; }

    // Bot: Which PMesh this draw is, so UE5 can section by asset instead of by material.
    // Bot: (mesh id << 6) | segment index; the segment is Phyre's material unit. 0 = unidentified.
    public required int              SegmentId    { get; init; }
    public required nint             RenderTarget { get; init; } // pointer identity only

    // Bot: CHR_TEXTURE_ANIMATION: the six AnimSampler texture ids, -1 where unbound. The rects and
    // layer weights ride in the material slot's anim block.
    public int[]? AnimTextureIds { get; init; }

    public uint FirstVertex => ByteOffset / CanonicalVertex.StrideBytes;
}
