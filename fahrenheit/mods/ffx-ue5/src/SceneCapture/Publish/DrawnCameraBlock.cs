using System;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: The cb0 camera block the frame was drawn with, taken from ConstantBufferShadow's CPU copy of the game's own
// write. Render thread only; cleared at each Present.
internal sealed unsafe class DrawnCameraBlock
{
    private const uint BlockBytes = 48 * 4;

    private readonly ConstantBufferShadow _shadow;
    private readonly byte[] _block = new byte[BlockBytes];

    public DrawnCameraBlock(ConstantBufferShadow shadow) => _shadow = shadow;

    public bool HasBlock { get; private set; }

    public ReadOnlySpan<float> Block => MemoryMarshal.Cast<byte, float>(_block);

    public void CaptureFromShadow(nint cameraConstantBuffer, uint byteWidth)
    {
        if (cameraConstantBuffer == 0) return;

        _shadow.Track(cameraConstantBuffer, byteWidth);

        fixed (byte* block = _block)
        {
            HasBlock = _shadow.TryRead(cameraConstantBuffer, 0, BlockBytes, block);
        }
    }

    public void CaptureBlock(ReadOnlySpan<float> block)
    {
        if (block.Length * sizeof(float) != BlockBytes) return;

        MemoryMarshal.AsBytes(block).CopyTo(_block);
        HasBlock = true;
    }

    public void Clear() => HasBlock = false;
}
