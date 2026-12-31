using System.Linq;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Where a battle character's actor stands from above, in FFX's units, and its facing; X is NaN without an actor.
internal readonly record struct GroundPlace(byte Chr, float X, float Z, float Facing);

// Bot: Reads where each combatant stands, for the harness's viewer.
internal static unsafe class BattlePlaceSource
{
    public static GroundPlace[] Read() => [.. CombatantSource.Read().Where(combatant => combatant.InFight).Select(combatant => PlaceOf((byte)combatant.Chr))];

    private static GroundPlace PlaceOf(byte chr)
    {
        Actor* actor = Globals.Battle.player_characters[chr].actor;
        return actor == null ? new GroundPlace(chr, float.NaN, 0, 0)
                             : new GroundPlace(chr, actor->chr_pos_vec.X, actor->chr_pos_vec.Z, actor->chr_rotation_rad);
    }
}
