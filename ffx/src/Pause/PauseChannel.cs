using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Mod side of FFX_UE5_Pause, shared with the plugin's UFFXPauseSubsystem. UE5 asks for a pause; FFX says whether
// a game is in play, where UE5's pause keys pause rather than reaching FFX.
internal sealed class PauseChannel
{
    private const string MmfName         = "FFX_UE5_Pause";
    private const int    Size            = 8;
    private const int    OffsetRequested = 0;
    private const int    OffsetFfxInPlay = 4;

    private readonly SharedMemoryChannel _channel = new();

    public void Open(FhLogger logger) => _channel.Open(MmfName, Size, MemoryMappedFileAccess.ReadWrite, logger);

    public bool IsRequested => _channel.ReadUInt32(OffsetRequested) != 0;

    public bool FfxInPlay
    {
        set => _channel.WriteUInt32(OffsetFfxInPlay, value ? 1u : 0u);
    }
}
