using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the shade FFX paints on the room's walkmesh to the plugin's FFXRoomShadeChannel: per triangle, its
// corners in field units and how lit each is. The serial brackets the record; odd means mid-write. It carries on from
// the section's last one, as the section outlives a restarted FFX while UE5 holds it, and a repeated serial reads as
// already seen.
internal sealed class RoomShadeChannel
{
    public const string MmfName  = "FFX_UE5_RoomShade";
    public const int    Capacity = 20000;

    private const int OffSerial     = 0;
    private const int OffCount      = 4;
    private const int OffTriangles  = 16;
    private const int TriangleSize  = 48;
    private const int OffLit        = 36;
    private const int MmfSize       = OffTriangles + Capacity * TriangleSize;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger            _logger;
    private uint _serial;

    public RoomShadeChannel(FhLogger logger)
    {
        _logger = logger;
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);
        _serial = (_channel.ReadUInt32(OffSerial) + 1) & ~1u;
    }

    public void Publish(IReadOnlyList<FfxShadedTriangle> triangles)
    {
        if (!_channel.IsOpen) return;

        if (triangles.Count > Capacity)
            _logger.Warning($"RoomShadeChannel - {triangles.Count} walkmesh triangles, room for {Capacity}; publishing the first {Capacity}");
        int count = Math.Min(triangles.Count, Capacity);

        _channel.WriteUInt32(OffSerial, ++_serial);
        _channel.WriteUInt32(OffCount, (uint)count);
        for (int index = 0; index < count; ++index)
        {
            FfxShadedTriangle triangle = triangles[index];
            int at = OffTriangles + index * TriangleSize;

            var a = triangle.A;
            var b = triangle.B;
            var c = triangle.C;
            _channel.WriteStruct(at, ref a);
            _channel.WriteStruct(at + 12, ref b);
            _channel.WriteStruct(at + 24, ref c);
            _channel.WriteSingle(at + OffLit, triangle.LitA);
            _channel.WriteSingle(at + OffLit + 4, triangle.LitB);
            _channel.WriteSingle(at + OffLit + 8, triangle.LitC);
        }
        _channel.WriteUInt32(OffSerial, ++_serial);
    }
}
