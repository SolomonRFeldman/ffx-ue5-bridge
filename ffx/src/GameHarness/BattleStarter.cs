using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Queues a battle the way event scripts do: atel call 0x7002 (FUN_007a3530) runs MsBattleLabelExe(id, 1,
// transition). The id is field << 16 | encounter, as Fahrenheit's BtlId names them; the field then fades into it.
internal static unsafe class BattleStarter
{
    // Bot: What MsBattleLabelExe sets Btl.battle_trigger to once it resolved the id to a formation.
    private const byte Queued = 2;

    public static bool TryStart(uint encounter, byte transition, FhLogger log)
    {
        byte* request = &Globals.Battle.btl->battle_trigger;
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() != 0 || *request == Queued)
        {
            log.Warning($"[game-harness] battle {encounter:X8} refused: a battle is already running or queued");
            return false;
        }

        Fahrenheit.FFX.FhCall.MsBattleLabelExe.fnptr!(encounter, 1, transition);
        if (*request != Queued)
        {
            log.Warning($"[game-harness] FFX didn't queue battle {encounter:X8}: no such encounter, or battles are locked");
            return false;
        }
        return true;
    }
}
