namespace FfxGameHarness;

// Bot: FFX's state at one game tick, as the mod's game harness publishes it.
public sealed record FfxSnapshot(
    uint   Tick,
    uint   Session,
    string Level,
    ushort RoomId,
    ushort MapNo,
    ushort StoryProgress,
    int    EventId,
    bool   InBattle,
    uint   ScriptedInputTicksLeft,
    uint   ScriptedPadPolls,
    MenuChoice?  MenuChoice,
    PlayerState? Player,
    int    BattleState,
    string Steer,
    string Encounters);

// Bot: The player-controlled actor in FFX's field units, y down. Facing and yaws are atan2(z, x) radians; Triangle is
// the walkmesh triangle under them, -1 off it. StickForwardYaw is the ground direction stick-up walks, from the
// camera; null while the camera has no ground axes.
public sealed record PlayerState(float X, float Y, float Z, float Facing, int Triangle, float? StickForwardYaw);

// Bot: The message-window choice FFX is waiting on (title menu, dialogue choices); Cursor is 0-based into Options,
// the option labels. A label is empty when FFX draws it as an image (the title menu's).
public sealed record MenuChoice(int Window, int Cursor, string[] Options);
