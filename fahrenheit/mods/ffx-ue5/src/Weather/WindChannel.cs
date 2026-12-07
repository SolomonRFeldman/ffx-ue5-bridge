using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes FFX's global wind to the plugin's FFXWindChannel whenever it changes. The serial brackets the record;
// odd means mid-write.
internal sealed class WindChannel
{
    public const string MmfName = "FFX_UE5_Wind";
    public const int    MmfSize = 64;

    private const int OffSerial   = 0;
    private const int OffStrength = 4;
    private const int OffYaw      = 8;
    private const int OffPitch    = 12;

    private readonly SharedMemoryChannel _channel = new();
    private uint     _serial;
    private FfxWind? _published;

    public WindChannel(FhLogger logger) => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public void Publish(FfxWind wind)
    {
        if (!_channel.IsOpen || wind == _published) return;
        _published = wind;

        _channel.WriteUInt32(OffSerial, ++_serial);
        _channel.WriteSingle(OffStrength, wind.Strength);
        _channel.WriteSingle(OffYaw, wind.YawDegrees);
        _channel.WriteSingle(OffPitch, wind.PitchDegrees);
        _channel.WriteUInt32(OffSerial, ++_serial);
    }
}
