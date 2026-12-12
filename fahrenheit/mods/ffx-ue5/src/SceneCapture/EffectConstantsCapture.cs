namespace FfxUe5;

// Bot: Reads a draw's shading constants out of the game's constant buffers, through the CPU-side shadow, never the GPU.
internal sealed unsafe class EffectConstantsCapture
{
    private readonly BoundPixelConstants _constants;

    public EffectConstantsCapture(BoundPixelConstants constants) => _constants = constants;

    // Bot: Null when any block cannot be read; UE5 then leaves the shading models that need them undrawn.
    public float[]? Read(params uint[] blockOffsets)
    {
        if (!_constants.TryOpen(out PixelConstants constants)) return null;

        const uint blockBytes = EffectShadingConstants.BlockBytes;
        var blocks = new float[blockOffsets.Length * EffectShadingConstants.FloatsPerBlock];

        fixed (float* destination = blocks)
        {
            for (int i = 0; i < blockOffsets.Length; i++)
            {
                byte* block = (byte*)(destination + i * EffectShadingConstants.FloatsPerBlock);
                if (!constants.TryRead(blockOffsets[i], blockBytes, block)) return null;
            }
        }

        return blocks;
    }
}
