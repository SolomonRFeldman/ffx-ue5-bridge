using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: The pixel shader's cb0 bound for the current draw, read through the CPU-side shadow, never the GPU.
internal readonly unsafe ref struct PixelConstants
{
    private readonly ConstantBufferShadow _shadow;
    private readonly nint _buffer;

    public PixelConstants(ConstantBufferShadow shadow, nint buffer)
    {
        _shadow = shadow;
        _buffer = buffer;
    }

    public bool TryRead(uint byteOffset, uint byteCount, byte* destination) =>
        _shadow.TryRead(_buffer, byteOffset, byteCount, destination);

    public bool TryRead<T>(uint byteOffset, out T value) where T : unmanaged
    {
        T read = default;
        bool found = _shadow.TryRead(_buffer, byteOffset, (uint)sizeof(T), (byte*)&read);
        value = read;
        return found;
    }
}

// Bot: Opens the draw's bound cb0 for reading. Draw thread. The shadow copies a buffer only once it has been opened
// here, so reads fail until FFX next writes it.
internal sealed unsafe class BoundPixelConstants
{
    private readonly PipelineStateShadow  _pipeline;
    private readonly ConstantBufferShadow _shadow;

    public BoundPixelConstants(PipelineStateShadow pipeline, ConstantBufferShadow shadow)
    {
        _pipeline = pipeline;
        _shadow   = shadow;
    }

    public bool TryOpen(out PixelConstants constants)
    {
        constants = default;

        nint bound = _pipeline.PixelConstantBuffer;
        if (bound == 0) return false;

        var buffer = (ID3D11Buffer*)bound;
        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(buffer).fnptr!(buffer, &desc);
        if (desc.ByteWidth == 0) return false;

        _shadow.Track(bound, desc.ByteWidth);
        constants = new PixelConstants(_shadow, bound);
        return true;
    }
}
