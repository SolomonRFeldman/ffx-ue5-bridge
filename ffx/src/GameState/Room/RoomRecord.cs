using System.Numerics;

namespace FfxUe5;

// Bot: The channel ffx.room: the room FFX is in, also through a battle, and the level it is played on. Compiled into
// ffx-game-harness as well, as the exits are, so none of it holds a Fahrenheit type.
internal readonly record struct RoomRecord(
    int    Id,
    string LevelName, // Bot: ex. "map/bsil/bsil05"
    string PlaceName,
    int    PreviousRoomId,
    int    Entrance,
    bool   Underwater);

// Bot: The channel ffx.room.exits.
internal readonly record struct ExitsRecord(ExitRecord[] Exits);

// Bot: A line on the ground, in field units, that moves the player to another room when they cross it while it's Armed.
internal readonly record struct ExitRecord(Vector3 Start, Vector3 End, bool Armed, ExitDestination[] Destinations);

// Bot: Where a room transition goes: Std 0x11's (room, entrance) arguments, -1 where the script computes one.
internal readonly record struct ExitDestination(short Room, short Entrance);
