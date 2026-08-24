namespace FfxUe5;

// Bot: Everything one captured draw tells UE5: where its vertices sit in the stream-output buffer
// and the material identity they render with.
internal sealed record SceneDrawRecord
{
    public required uint             VertexCount  { get; init; }
    public required uint             ByteOffset   { get; init; }
    public required int              TextureId    { get; init; }
    public required FfxMainShader    MainShader   { get; init; }
    public required SceneEffectDraw  Effect       { get; init; }

    // Bot: The draw's own D3D blend equation; Effect.Blend is meaningless without a shading model.
    public required FfxEffectBlend   BlendEquation { get; init; }
    public required bool             HasSoftParticle { get; init; }

    public required int              MaterialSlot { get; init; }
    public required bool             HasAlphaThreshold { get; init; }
    public required int              AlphaThresholdComponent { get; init; }

    public required nint             RenderTarget { get; init; } // pointer identity only

    public uint FirstVertex => ByteOffset / CanonicalVertex.StrideBytes;
}
