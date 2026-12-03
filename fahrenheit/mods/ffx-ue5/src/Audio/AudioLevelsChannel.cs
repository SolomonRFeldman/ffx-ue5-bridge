using System.IO.MemoryMappedFiles;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: FFX's Music, Voice and SFX levels in percent.
internal readonly record struct AudioLevels(int Music, int Voice, int Sfx);

// Bot: Mod side of FFX_UE5_AudioLevels, written by the plugin's FFXAudioLevelsSubsystem: the levels UE5's settings hold, and a
// version UE5 bumps after writing each change (0 until UE5 first writes).
internal sealed class AudioLevelsChannel
{
    private const string MmfName       = "FFX_UE5_AudioLevels";
    private const int    Size          = 16;
    private const int    OffsetVersion = 0;
    private const int    OffsetMusic   = 4;
    private const int    OffsetVoice   = 8;
    private const int    OffsetSfx     = 12;

    private readonly SharedMemoryChannel _channel = new();

    public void Open(FhLogger logger) => _channel.Open(MmfName, Size, MemoryMappedFileAccess.ReadWrite, logger);

    public uint Version
    {
        get
        {
            uint version = _channel.ReadUInt32(OffsetVersion);
            Interlocked.MemoryBarrier();
            return version;
        }
    }

    public AudioLevels Levels => new(
        (int)_channel.ReadUInt32(OffsetMusic),
        (int)_channel.ReadUInt32(OffsetVoice),
        (int)_channel.ReadUInt32(OffsetSfx));
}
