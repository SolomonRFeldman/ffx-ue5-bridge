using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads a draw's material constants out of the game's constant buffers - through the CPU-side
// shadow, never the GPU - and writes them into the per-draw slot arrays the pack shader uploads.
internal sealed unsafe class SceneMaterialSlotCapture
{
    private readonly PipelineStateShadow _pipeline;
    private readonly ConstantBufferShadow _shadow;
    private readonly SceneMaterialColourCapture _materialColourCapture;

    public SceneMaterialSlotCapture(
        PipelineStateShadow pipeline,
        ConstantBufferShadow shadow,
        SceneMaterialColourCapture materialColourCapture)
    {
        _pipeline              = pipeline;
        _shadow                = shadow;
        _materialColourCapture = materialColourCapture;
    }

    public int CaptureMaterial(
        ID3D11Device* device, int slot, uint colourOffset, int alphaThresholdOffset)
    {
        nint constantBuffer = _pipeline.PixelConstantBuffer;
        if (constantBuffer == 0 || !_materialColourCapture.EnsureCreated(device)) return -1;

        if (!TrackConstantBuffer(constantBuffer, out uint byteWidth)) return -1;
        if (colourOffset + SceneMaterialColourCapture.SpanBytes > byteWidth) return -1;

        byte* span = stackalloc byte[(int)SceneMaterialColourCapture.SpanBytes];
        if (!_shadow.TryRead(constantBuffer, colourOffset, SceneMaterialColourCapture.SpanBytes, span))
            return -1;

        _materialColourCapture.WriteColour((uint)slot, span);

        // Bot: Whole 16-byte blocks, so align down and let the consumer pick the component.
        if (alphaThresholdOffset >= 0)
        {
            uint scalarBlock = (uint)alphaThresholdOffset & ~15u;
            if (scalarBlock + SceneMaterialColourCapture.SpanBytes <= byteWidth
             && _shadow.TryRead(constantBuffer, scalarBlock, SceneMaterialColourCapture.SpanBytes, span))
                _materialColourCapture.WriteScalarBlock((uint)slot, span);
        }

        return slot;
    }

    public int CaptureSoftParticleBlock(ID3D11Device* device, int slot, uint blockOffset)
    {
        nint constantBuffer = _pipeline.PixelConstantBuffer;
        if (constantBuffer == 0 || !_materialColourCapture.EnsureCreated(device)) return -1;

        if (!TrackConstantBuffer(constantBuffer, out uint byteWidth)) return -1;
        if (blockOffset + SceneMaterialColourCapture.SpanBytes > byteWidth) return -1;

        byte* span = stackalloc byte[(int)SceneMaterialColourCapture.SpanBytes];
        if (!_shadow.TryRead(constantBuffer, blockOffset, SceneMaterialColourCapture.SpanBytes, span))
            return -1;

        _materialColourCapture.WriteScalarBlock((uint)slot, span);
        return slot;
    }

    // Bot: Null when any block cannot be read; UE5 then leaves the shading models that need them undrawn.
    public float[]? CaptureEffectConstants(uint[] blockOffsets)
    {
        nint constantBuffer = _pipeline.PixelConstantBuffer;
        if (constantBuffer == 0 || !TrackConstantBuffer(constantBuffer, out uint byteWidth)) return null;

        const uint blockBytes = EffectShadingConstants.BlockBytes;
        var constants = new float[blockOffsets.Length * EffectShadingConstants.FloatsPerBlock];

        fixed (float* destination = constants)
        {
            for (int i = 0; i < blockOffsets.Length; i++)
            {
                if (blockOffsets[i] + blockBytes > byteWidth) return null;

                byte* block = (byte*)(destination + i * EffectShadingConstants.FloatsPerBlock);
                if (!_shadow.TryRead(constantBuffer, blockOffsets[i], blockBytes, block)) return null;
            }
        }

        return constants;
    }

    private bool TrackConstantBuffer(nint constantBuffer, out uint byteWidth)
    {
        var buffer = (ID3D11Buffer*)constantBuffer;

        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(buffer).fnptr!(buffer, &desc);

        byteWidth = desc.ByteWidth;
        _shadow.Track(constantBuffer, desc.ByteWidth);
        return byteWidth != 0;
    }
}
