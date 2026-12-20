using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Whether a field script holds the player: a scene, a talk or a chest took control, or a message waits. Never in battle.
internal static unsafe class ScriptTakeover
{
    // Bot: A flag byte of the field's script controller, the first; FUN_00871f30 sets bit 0x10 each field update while the
    // player lacks control (script call 0x5E) or a message window is open.
    private const int  OffsetFlags  = 3;
    private const byte HeldByScript = 0x10;

    private static readonly CachedCall<Fahrenheit.FhCall.d_MsBattleCheck> BattleCheck = new(() => Fahrenheit.FhCall.MsBattleCheck);

    public static bool IsActive()
        => (((byte*)Globals.Atel.controllers)[OffsetFlags] & HeldByScript) != 0 && BattleCheck.Function() == 0;
}
