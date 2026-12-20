using Fahrenheit;

namespace FfxUe5;

// Bot: Queues a battle the way event scripts do: atel call 0x7002 (FUN_007a3530) runs MsBattleLabelExe(id, 1,
// transition). The id is field << 16 | encounter, as Fahrenheit's BtlId names them; the field then fades into it.
internal static unsafe class BattleStarter
{
    // Bot: DAT_0112a8e2, MsBattleLabelExe sets it to Queued once it resolved the id to a formation.
    private const nint BattleRequestRva = 0xD2A8E2;
    private const byte Queued = 2;

    public static bool TryStart(uint encounter, byte transition, FhLogger log)
    {
        byte* request = FhUtil.ptr_at<byte>(BattleRequestRva);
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
