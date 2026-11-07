using System;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Proof of concept. What UE5 needs of a game update before FFX draws it, published at PostUpdate: the gate's step
// count, the update's frameId (its Present stamps the same one on the mirror pixels), and its camera. Read by the
// plugin's FFXEarlyFrameChannel. The serial brackets the record; odd means mid-write.
internal sealed class EarlyFrameChannel
{
    public const string MmfName = "FFX_UE5_EarlyFrame";
    public const int    MmfSize = 256;

    private const int OffSerial  = 0;
    private const int OffStep    = 4;
    private const int OffFrameId = 8;
    private const int OffFlags   = 12;
    private const int OffBlock   = 16;

    private const uint FlagHasCamera     = 1u << 0;
    private const uint FlagFromGameState = 1u << 1;

    private const int BlockBytes = 48 * sizeof(float);

    private readonly SharedMemoryChannel _channel = new();
    private readonly byte[] _block = new byte[BlockBytes];
    private uint _serial;

    public EarlyFrameChannel(FhLogger logger) => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public void Publish(uint step, uint frameId, float[]? camera, bool fromGameState)
    {
        if (!_channel.IsOpen) return;

        if (camera is not null) MemoryMarshal.AsBytes(camera.AsSpan()).CopyTo(_block);
        uint flags = (camera is not null ? FlagHasCamera : 0) | (fromGameState ? FlagFromGameState : 0);

        _channel.WriteUInt32(OffSerial, ++_serial);
        _channel.WriteUInt32(OffStep, step);
        _channel.WriteUInt32(OffFrameId, frameId);
        _channel.WriteUInt32(OffFlags, flags);
        _channel.WriteBytes(OffBlock, _block, BlockBytes);
        _channel.WriteUInt32(OffSerial, ++_serial);
    }
}
