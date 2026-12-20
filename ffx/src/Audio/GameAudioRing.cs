using System;
using System.IO.MemoryMappedFiles;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Mod side of FFX_UE5_GameAudio, read by the plugin's FFXGameAudioRing: FFX's mixed sound as interleaved float
// frames in a ring, with a running count of frames written. The header is filled before the magic, so a reader that
// sees the magic sees a whole header; each block's samples are in place before the count moves past them.
internal sealed unsafe class GameAudioRing
{
    public const int Channels = 2;

    private const string MmfName        = "FFX_UE5_GameAudio";
    private const uint   Magic          = 0x55415846; // Bot: "FXAU"
    private const int    CapacityFrames = 16384;
    private const int    HeaderSize     = 64;
    private const int    Size           = HeaderSize + CapacityFrames * Channels * sizeof(float);

    private const int OffsetMagic          = 0;
    private const int OffsetSession        = 4;
    private const int OffsetSampleRate     = 8;
    private const int OffsetChannels       = 12;
    private const int OffsetCapacityFrames = 16;
    private const int OffsetWrittenFrames  = 20;

    private MemoryMappedFile?         _mmf;
    private MemoryMappedViewAccessor? _view;
    private byte*  _base;
    private float* _samples;
    private uint   _writtenFrames;

    public bool Open(int sampleRate, FhLogger logger)
    {
        try
        {
            _mmf  = MemoryMappedFile.CreateOrOpen(MmfName, Size);
            _view = _mmf.CreateViewAccessor(0, Size, MemoryMappedFileAccess.ReadWrite);
            _view.SafeMemoryMappedViewHandle.AcquirePointer(ref _base);
        }
        catch (Exception ex)
        {
            logger.Error($"[game-audio] Couldn't open {MmfName}: {ex.Message}");
            return false;
        }

        _base += _view.PointerOffset;
        _samples = (float*)(_base + HeaderSize);

        Volatile.Write(ref *(uint*)(_base + OffsetMagic), 0);
        *(uint*)(_base + OffsetSession)        = (uint)Environment.ProcessId;
        *(uint*)(_base + OffsetSampleRate)     = (uint)sampleRate;
        *(uint*)(_base + OffsetChannels)       = Channels;
        *(uint*)(_base + OffsetCapacityFrames) = CapacityFrames;
        *(uint*)(_base + OffsetWrittenFrames)  = 0;
        Volatile.Write(ref *(uint*)(_base + OffsetMagic), Magic);
        return true;
    }

    // Bot: FMOD's mixer thread only; allocates nothing.
    public void Write(float* frames, int frameCount)
    {
        int start = (int)(_writtenFrames % CapacityFrames);
        int first = Math.Min(frameCount, CapacityFrames - start);

        new ReadOnlySpan<float>(frames, first * Channels).CopyTo(new Span<float>(_samples + start * Channels, first * Channels));
        if (first < frameCount)
            new ReadOnlySpan<float>(frames + first * Channels, (frameCount - first) * Channels).CopyTo(new Span<float>(_samples, (frameCount - first) * Channels));

        _writtenFrames += (uint)frameCount;
        Volatile.Write(ref *(uint*)(_base + OffsetWrittenFrames), _writtenFrames);
    }
}
