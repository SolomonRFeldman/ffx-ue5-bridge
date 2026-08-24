using System;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the frame's cb0 camera block over shared memory, taken from ConstantBufferShadow's CPU
// copy of the game's own write. The serial brackets the payload; odd means mid-write. The frameId it
// stamps is the key UE5 pairs the mirror ring's pixels by.
internal sealed unsafe class CameraLatchChannel
{
    public const string MmfName = "FFX_UE5_CameraLatch";
    public const int    MmfSize = 256;

    private const int OffSerial  = 0;
    private const int OffFrameId = 4;
    private const int OffBlock   = 8;

    private const uint BlockBytes = 48 * 4;

    private readonly SharedMemoryChannel _channel = new();
    private readonly ConstantBufferShadow _shadow;
    private readonly byte[] _block = new byte[BlockBytes];

    private bool _blockPending;
    private uint _frameId;
    private uint _serial;

    public uint CurrentFrameId => _frameId;

    public CameraLatchChannel(ConstantBufferShadow shadow, FhLogger logger)
    {
        _shadow = shadow;
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);
    }

    public void CaptureFromShadow(nint cameraConstantBuffer, uint byteWidth)
    {
        if (!_channel.IsOpen || cameraConstantBuffer == 0) return;

        _shadow.Track(cameraConstantBuffer, byteWidth);

        fixed (byte* block = _block)
        {
            _blockPending = _shadow.TryRead(cameraConstantBuffer, 0, BlockBytes, block);
        }
    }

    public void CaptureBlock(ReadOnlySpan<float> block)
    {
        if (!_channel.IsOpen || block.Length * sizeof(float) != BlockBytes) return;

        MemoryMarshal.AsBytes(block).CopyTo(_block);
        _blockPending = true;
    }

    public void PublishAtPresent()
    {
        if (!_blockPending || !_channel.IsOpen) return;
        _blockPending = false;

        _channel.WriteUInt32(OffSerial, ++_serial);
        _channel.WriteUInt32(OffFrameId, ++_frameId);
        _channel.WriteBytes(OffBlock, _block, (int)BlockBytes);
        _channel.WriteUInt32(OffSerial, ++_serial);
    }
}
