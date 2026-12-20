using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX.Ids;

namespace FfxUe5;

// Bot: FFX's developer battle debug, as atel call 0x707D (FUN_007a81f0) applies it: a toggle sets its byte(s) in the
// Btl globals, which battles read and nothing resets in the retail game; a grant runs once and edits the save data
// (every ability, item, summon, or SP and gil).
internal static unsafe class BattleDebug
{
    // Bot: DAT_0112a8f8 is monster invincibility, DAT_0112a8f9 player invincibility; ALL_INVINCIBLE sets both.
    private static readonly Dictionary<int, nint[]> ToggleBytes = new()
    {
        [BtlDbgFlagId.BTL_DBG_PLY_INVINCIBLE]      = [0xD2A8F9],
        [BtlDbgFlagId.BTL_DBG_ALL_INVINCIBLE]      = [0xD2A8F8, 0xD2A8F9],
        [BtlDbgFlagId.BTL_DBG_ENEMY_COMMAND_INPUT] = [0xD2A8FA],
        [BtlDbgFlagId.BTL_DBG_NO_MP_CONSUMPTION]   = [0xD2A901],
        [BtlDbgFlagId.BTL_DBG_LIMIT_ANY_TIME]      = [0xD2A90C],
        [BtlDbgFlagId.BTL_DBG_NO_DAMAGE_RNG]       = [0xD2A908],
        [BtlDbgFlagId.BTL_DBG_NO_CRITICALS]        = [0xD2A909],
        [BtlDbgFlagId.BTL_DBG_ALWAYS_HIT]          = [0xD2A90A],
        [BtlDbgFlagId.BTL_DBG_OUTPUT_BTL_INFO]     = [0xD2A90B],
        [BtlDbgFlagId.BTL_DBG_MON_INVINCIBLE]      = [0xD2A8F8],
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_CRIT]     = [0xD2A90D],
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_1]        = [0xD2A90E],
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_9999]     = [0xD2A90F],
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_99999]    = [0xD2A910],
        [BtlDbgFlagId.BTL_DBG_ALWAYS_RARE_DROP]    = [0xD2A911],
        [BtlDbgFlagId.BTL_DBG_100X_AP]             = [0xD2A912],
        [BtlDbgFlagId.BTL_DBG_100X_GIL]            = [0xD2A913],
        [BtlDbgFlagId.BTL_DBG_NO_OVERKILLS]        = [0xD2A914],
        [BtlDbgFlagId.BTL_DBG_COMMAND_SKIP]        = [0xD2A922],
        [BtlDbgFlagId.BTL_DBG_PERMANENT_SENSOR]    = [0xD2A915],
        [BtlDbgFlagId.BTL_DBG_FIRST_STRIKE]        = [0xD2A923],
    };

    // Bot: FUN_007849d0 items, FUN_00784ae0 + FUN_007849c0 SP then gil, FUN_007848b0 commands, FUN_00784b60 summons.
    private static readonly Dictionary<int, nint[]> GrantFunctions = new()
    {
        [BtlDbgFlagId.BTL_DBG_FULL_ITEMS]    = [0x3849D0],
        [BtlDbgFlagId.BTL_DBG_FULL_SP_GIL]   = [0x384AE0, 0x3849C0],
        [BtlDbgFlagId.BTL_DBG_FULL_COMMANDS] = [0x3848B0],
        [BtlDbgFlagId.BTL_DBG_FULL_SUMMONS]  = [0x384B60],
    };

    public static bool TryApply(int flag, bool on, FhLogger log)
    {
        if (ToggleBytes.TryGetValue(flag, out nint[]? bytes))
        {
            foreach (nint rva in bytes) *FhUtil.ptr_at<byte>(rva) = on ? (byte)1 : (byte)0;
            return true;
        }
        if (GrantFunctions.TryGetValue(flag, out nint[]? grants))
        {
            if (!on)
            {
                log.Warning($"[game-harness] battle debug {flag} is a one-off grant; it can't be turned off");
                return false;
            }
            foreach (nint rva in grants) ((delegate* unmanaged[Cdecl]<void>)FhUtil.ptr_at<byte>(rva))();
            return true;
        }
        log.Warning($"[game-harness] no battle debug flag {flag}");
        return false;
    }
}
