using System;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

/// <summary>
///     Bot: Reads the player's pad and keyboard as UE5 writes them (FFXInputData.h): nothing pressed unless UE5's frame
///     counter advanced within <see cref="StaleTimeoutMs"/>, so a UE5 that stops writing leaves no key held. Each reader
///     has its own, used from one thread.
/// </summary>
internal sealed class Ue5InputChannel
{
    private const string MmfName = "FFX_UE5_Input";
    private const int    MmfSize = 64;

    private const long StaleTimeoutMs = 500;

    private const int OffsetFrame        = 0;
    private const int OffsetPadButtons   = 4;
    private const int OffsetSticks       = 8;
    private const int OffsetKeyboardKeys = 24;

    private readonly SharedMemoryChannel _channel = new();

    private uint _lastObservedFrame;
    private long _lastFrameChangeMs;

    public void Open(FhLogger logger) => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.Read, logger);

    public Ue5InputState Read()
    {
        uint frame = _channel.ReadUInt32(OffsetFrame);
        long now   = Environment.TickCount64;
        if (frame != _lastObservedFrame)
        {
            _lastObservedFrame = frame;
            _lastFrameChangeMs = now;
        }

        // Bot: Frame 0 is a block UE5 never wrote.
        if (frame == 0 || now - _lastFrameChangeMs >= StaleTimeoutMs) return default;

        return new Ue5InputState(_channel.ReadUInt32(OffsetPadButtons), Stick(0), Stick(1), Stick(2), Stick(3),
                                 new UInt128(KeyWords(2), KeyWords(0)));
    }

    private float Stick(int axis) => _channel.ReadSingle(OffsetSticks + axis * sizeof(float));

    private ulong KeyWords(int word)
        => _channel.ReadUInt32(OffsetKeyboardKeys + word * sizeof(uint))
         | (ulong)_channel.ReadUInt32(OffsetKeyboardKeys + (word + 1) * sizeof(uint)) << 32;
}
