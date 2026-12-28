using System.Collections.Generic;
using System.Linq;
using System.Numerics;

using FfxUe5;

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

// Bot: Reads the room's exits, as FFX sends them to UE5's room subsystem.
internal sealed class ExitsReader
{
    private readonly ChannelStateReader<ExitsRecord, IReadOnlyList<RoomExit>> _channel = new("ffx.room.exits", "exits", ExitsOf);

    public IReadOnlyList<RoomExit> Current() => _channel.TryGet() ?? throw new HarnessException("FFX has no room's exits yet");

    public RoomExit Get(int index)
    {
        IReadOnlyList<RoomExit> exits = Current();
        if (index < 0 || index >= exits.Count)
            throw new HarnessException($"no exit {index}: this room has {exits.Count} (walkmesh lists them)");
        return exits[index];
    }

    private static IReadOnlyList<RoomExit> ExitsOf(ExitsRecord record)
        => [.. record.Exits.Select((exit, index) => new RoomExit(index, Ground(exit.Start), Ground(exit.End), exit.Armed,
            [.. exit.Destinations.Select(to => new ExitDestination(to.Room, to.Entrance))]))];

    private static Vector2 Ground(Vector3 field) => new(field.X, field.Z);
}
