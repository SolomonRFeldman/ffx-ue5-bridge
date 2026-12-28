using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Whether a battle is on.
internal static unsafe class FfxBattle
{
    private const byte NoBattle = 0;

    // Bot: FUN_00783020's steps from queuing a battle to having its level in.
    private const byte Queued       = 4;
    private const byte LevelLoads   = 9;
    private const byte LevelSettles = 0x22;

    private static readonly CachedCall<Fahrenheit.FhCall.d_MsBattleCheck> BattleCheck = new(() => Fahrenheit.FhCall.MsBattleCheck);

    public static bool IsOn => BattleCheck.Function() != 0;

    public static bool IsLoading => State is >= Queued and <= LevelLoads or LevelSettles;

    // Bot: From the first turn until FUN_00785fc0 has copied the fighters back into the save, in the same update.
    public static bool HasFighters => State != NoBattle && !IsLoading && Globals.Battle.player_characters != null;

    private static byte State => Globals.Battle.btl->battle_state;
}
