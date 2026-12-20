using System;

namespace FfxUe5;

internal sealed class BackdropCamera
{
    private const int BlockFloats = 48;

    private const int ViewBase       = 16;
    private const int ProjectionBase = 32;

    private readonly float[] _block = new float[BlockFloats];

    public ReadOnlySpan<float> Block => _block;

    public bool TryBuild(BackdropDepth depth)
    {
        if (!depth.HasValues) return false;

        Array.Clear(_block);

        _block[ViewBase +  0] = 1.0f;
        _block[ViewBase +  5] = 1.0f;
        _block[ViewBase + 10] = 1.0f;
        _block[ViewBase + 15] = 1.0f;

        _block[ProjectionBase +  0] =  1.0f;
        _block[ProjectionBase +  5] =  1.0f;
        _block[ProjectionBase + 10] = -depth.B;
        _block[ProjectionBase + 11] = -depth.A;
        _block[ProjectionBase + 14] = -1.0f;

        return true;
    }
}
