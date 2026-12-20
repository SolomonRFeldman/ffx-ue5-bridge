namespace FfxUe5;

// Bot: The cb0 constants a shading model needs beyond its artwork and tint, carried as whole 16-byte
// blocks in the order UE5 reads them: Clut's ramp (colBs, colSs, lv) and SubtractTarget's scene
// addressing (UvScaleBias). A pixel shader takes the first set its reflection data holds in full.
internal static class EffectShadingConstants
{
    public const int MaxBlocks      = 3;
    public const int FloatsPerBlock = 4;
    public const int BlockBytes     = FloatsPerBlock * sizeof(float);

    public static readonly string[][] Sets =
    [
        ["colBs", "colSs", "lv"],
        ["UvScaleBias"],
    ];
}
