using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Mod side of FFX_UE5_Rumble, read by the plugin's FFXRumble: how hard FFX runs its pad's motors, each 0 to 1, and a
// count that moves with every write, so motors FFX stops updating count as off.
internal sealed class RumbleChannel
{
    private const string MmfName     = "FFX_UE5_Rumble";
    private const int    Size        = 12;
    private const int    OffsetCount = 0;
    private const int    OffsetLarge = 4;
    private const int    OffsetSmall = 8;

    private readonly SharedMemoryChannel _channel = new();

    private uint _count;

    public void Open(FhLogger logger) => _channel.Open(MmfName, Size, MemoryMappedFileAccess.ReadWrite, logger);

    public void Write(float large, float small)
    {
        _channel.WriteSingle(OffsetLarge, large);
        _channel.WriteSingle(OffsetSmall, small);
        _channel.WriteUInt32(OffsetCount, ++_count);
    }
}
