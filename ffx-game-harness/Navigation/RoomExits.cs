using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Numerics;

using FfxUe5;

using static FfxUe5.ExitsLayout;

namespace FfxGameHarness;

// Bot: Where an exit leads: FFX's room id and entrance, -1 where the room's script computes it at run time.
public sealed record ExitDestination(int Room, int Entrance);

// Bot: One of the room's exits as FFX's script holds it: a trigger line on the ground (Start-End, x and z) that moves
// rooms when the player walks across it, in either direction. Armed is false while the script has it switched off.
public sealed record RoomExit(int Index, Vector2 Start, Vector2 End, bool Armed, IReadOnlyList<ExitDestination> Destinations)
{
    public Vector2 Middle => (Start + End) / 2;

    // Bot: A point Distance past the middle of the line, on the side away from from: walking there crosses it.
    public Vector2 Beyond(Vector2 from, float distance)
    {
        Vector2 along  = Vector2.Normalize(End - Start);
        var     normal = new Vector2(-along.Y, along.X);
        float   side   = Vector2.Dot(from - Middle, normal) >= 0 ? -1 : 1;
        return Middle + normal * side * distance;
    }
}

// Bot: Reads FFX_UE5_GameHarnessExits, the room's exits as the mod last published them.
internal sealed class ExitsReader : IDisposable
{
    private readonly GenerationalSectionReader<IReadOnlyList<RoomExit>> _section = new(AnchorName, [LayoutVersion], "exits", (view, _) => Load(view));

    public IReadOnlyList<RoomExit> Current() => _section.Current();

    public RoomExit Get(int index)
    {
        IReadOnlyList<RoomExit> exits = Current();
        if (index < 0 || index >= exits.Count)
            throw new HarnessException($"no exit {index}: this room has {exits.Count} (walkmesh lists them)");
        return exits[index];
    }

    private static IReadOnlyList<RoomExit> Load(MemoryMappedViewAccessor view)
    {
        int count = (int)view.ReadUInt32(OffExitCount);
        var exits = new List<RoomExit>(count);
        int at = OffExits;
        for (int i = 0; i < count; i++)
        {
            bool armed        = view.ReadByte(at + OffExitArmed) != 0;
            int  destinations = view.ReadByte(at + OffExitDestinationCount);
            var  start        = ReadGroundPoint(view, at + OffExitStart);
            var  end          = ReadGroundPoint(view, at + OffExitEnd);
            at += ExitHeaderSize;

            var leadsTo = new List<ExitDestination>(destinations);
            for (int d = 0; d < destinations; d++, at += DestinationSize)
                leadsTo.Add(new ExitDestination(view.ReadInt16(at), view.ReadInt16(at + OffDestinationEntrance)));

            exits.Add(new RoomExit(i, start, end, armed, leadsTo));
        }
        return exits;
    }

    // Bot: x and z of a field-units point; y is height.
    private static Vector2 ReadGroundPoint(MemoryMappedViewAccessor view, int at)
        => new(view.ReadSingle(at), view.ReadSingle(at + 2 * sizeof(float)));

    public void Dispose() => _section.Dispose();
}
