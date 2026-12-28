using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Reads the level FFX has loaded, keeping the one it leaves until the next room is in, and the one it is about to load.
internal sealed unsafe class LevelSource
{
    // Bot: FUN_00783020's steps from queuing a battle to having its level in.
    private const byte BattleQueued       = 4;
    private const byte BattleLevelLoads   = 9;
    private const byte BattleLevelSettles = 0x22;

    private string? _loaded;

    // Bot: Null until FFX's first room is in.
    public LevelRecord? Read()
    {
        if (RoomArrival.IsIn) _loaded = LevelNames.ReadLoaded();
        if (_loaded is null) return null;

        string next = RoomArrival.IsIn ? NextBattleLevel() : NextRoom.Read().LevelName;
        return new LevelRecord(_loaded, next == _loaded ? "" : next);
    }

    private static string NextBattleLevel()
        => Globals.Battle.btl->battle_state is >= BattleQueued and <= BattleLevelLoads or BattleLevelSettles
            ? LevelNames.Of(Globals.Battle.btl->battlefield_id)
            : "";
}
