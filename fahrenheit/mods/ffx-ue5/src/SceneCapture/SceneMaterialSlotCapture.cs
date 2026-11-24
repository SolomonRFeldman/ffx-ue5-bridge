using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Reads a draw's material constants out of the game's constant buffers - through the CPU-side
// shadow, never the GPU - and writes them into the per-draw slot arrays the pack shader uploads.
internal sealed unsafe class SceneMaterialSlotCapture
{
    private readonly BoundPixelConstants _constants;
    private readonly SceneMaterialColourCapture _materialColourCapture;

    public SceneMaterialSlotCapture(
        BoundPixelConstants constants,
        SceneMaterialColourCapture materialColourCapture)
    {
        _constants             = constants;
        _materialColourCapture = materialColourCapture;
    }

    public int CaptureMaterial(
        ID3D11Device* device, int slot, uint colourOffset, int alphaThresholdOffset)
    {
        if (!_constants.TryOpen(out PixelConstants constants) || !_materialColourCapture.EnsureCreated(device)) return -1;

        byte* span = stackalloc byte[(int)SceneMaterialColourCapture.SpanBytes];
        if (!constants.TryRead(colourOffset, SceneMaterialColourCapture.SpanBytes, span)) return -1;

        _materialColourCapture.WriteColour((uint)slot, span);

        // Bot: Whole 16-byte blocks, so align down and let the consumer pick the component.
        if (alphaThresholdOffset >= 0
         && constants.TryRead((uint)alphaThresholdOffset & ~15u, SceneMaterialColourCapture.SpanBytes, span))
            _materialColourCapture.WriteScalarBlock((uint)slot, span);

        return slot;
    }

    public int CaptureSoftParticleBlock(ID3D11Device* device, int slot, uint blockOffset)
    {
        if (!_constants.TryOpen(out PixelConstants constants) || !_materialColourCapture.EnsureCreated(device)) return -1;

        byte* span = stackalloc byte[(int)SceneMaterialColourCapture.SpanBytes];
        if (!constants.TryRead(blockOffset, SceneMaterialColourCapture.SpanBytes, span)) return -1;

        _materialColourCapture.WriteScalarBlock((uint)slot, span);
        return slot;
    }

    // Bot: Null when any block cannot be read; UE5 then leaves the shading models that need them undrawn.
    public float[]? CaptureEffectConstants(uint[] blockOffsets)
    {
        if (!_constants.TryOpen(out PixelConstants constants)) return null;

        const uint blockBytes = EffectShadingConstants.BlockBytes;
        var effectConstants = new float[blockOffsets.Length * EffectShadingConstants.FloatsPerBlock];

        fixed (float* destination = effectConstants)
        {
            for (int i = 0; i < blockOffsets.Length; i++)
            {
                byte* block = (byte*)(destination + i * EffectShadingConstants.FloatsPerBlock);
                if (!constants.TryRead(blockOffsets[i], blockBytes, block)) return null;
            }
        }

        return effectConstants;
    }
}
