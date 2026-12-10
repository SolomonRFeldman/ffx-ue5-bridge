using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Linq;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the room's character lighting to the plugin's FFXRoomLightsChannel whenever it changes: FFX's rig,
// its character fog, how lit the player's spot is and the point lights its scripts place. The serial brackets the record; odd means mid-write.
internal sealed class RoomLightsChannel
{
    public const string MmfName  = "FFX_UE5_RoomLights";
    public const int    Capacity = 64;

    private const int OffSerial    = 0;
    private const int OffCount     = 4;
    private const int OffRig       = 16;
    private const int RigLightSize = 24;
    private const int OffAmbient   = OffRig + 3 * RigLightSize;
    private const int OffFog       = OffAmbient + 12;
    private const int OffSpotLight = 128;
    private const int OffLights    = 144;
    private const int LightStride  = 32;
    private const int MmfSize      = OffLights + Capacity * LightStride;

    private const int OffPosition = 0;
    private const int OffColour   = 12;
    private const int OffRadius   = 24;
    private const int OffFalloff  = 28;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger            _logger;
    private readonly List<FfxRoomLight>  _published = new();
    private FfxRoomRig _publishedRig;
    private FfxRoomFog _publishedFog;
    private float _publishedSpotLight;
    private uint _serial;
    private bool _warnedOverCapacity;

    public RoomLightsChannel(FhLogger logger)
    {
        _logger = logger;
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);
    }

    public void Publish(FfxRoomRig rig, FfxRoomFog fog, float spotLight, IReadOnlyList<FfxRoomLight> lights)
    {
        if (!_channel.IsOpen) return;
        if (rig == _publishedRig && fog == _publishedFog && spotLight == _publishedSpotLight && lights.SequenceEqual(_published)) return;

        if (lights.Count > Capacity && !_warnedOverCapacity)
        {
            _logger.Warning($"RoomLightsChannel - {lights.Count} lights, room for {Capacity}; publishing the first {Capacity}");
            _warnedOverCapacity = true;
        }
        int count = Math.Min(lights.Count, Capacity);

        _publishedRig = rig;
        _publishedFog = fog;
        _publishedSpotLight = spotLight;
        _published.Clear();
        _published.AddRange(lights);

        _channel.WriteUInt32(OffSerial, ++_serial);
        WriteRigLight(OffRig, rig.First);
        WriteRigLight(OffRig + RigLightSize, rig.Second);
        WriteRigLight(OffRig + 2 * RigLightSize, rig.Third);
        var ambient = rig.Ambient;
        _channel.WriteStruct(OffAmbient, ref ambient);
        WriteFog(fog);
        _channel.WriteSingle(OffSpotLight, spotLight);

        _channel.WriteUInt32(OffCount, (uint)count);
        for (int index = 0; index < count; ++index)
        {
            FfxRoomLight light = lights[index];
            int at = OffLights + index * LightStride;

            var position = light.FieldPosition;
            var colour   = light.Colour;
            _channel.WriteStruct(at + OffPosition, ref position);
            _channel.WriteStruct(at + OffColour, ref colour);
            _channel.WriteSingle(at + OffRadius, light.Radius);
            _channel.WriteSingle(at + OffFalloff, light.FalloffExponent);
        }
        _channel.WriteUInt32(OffSerial, ++_serial);
    }

    private void WriteFog(FfxRoomFog fog)
    {
        var colour = fog.Colour;
        _channel.WriteStruct(OffFog, ref colour);
        _channel.WriteSingle(OffFog + 12, fog.Near);
        _channel.WriteSingle(OffFog + 16, fog.Far);
        _channel.WriteSingle(OffFog + 20, fog.Curve);
        _channel.WriteSingle(OffFog + 24, fog.Limit);
    }

    private void WriteRigLight(int at, FfxRigLight light)
    {
        var colour    = light.Colour;
        var direction = light.Direction;
        _channel.WriteStruct(at, ref colour);
        _channel.WriteStruct(at + 12, ref direction);
    }
}
