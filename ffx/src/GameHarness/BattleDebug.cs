using System;
using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;
using Fahrenheit.FFX.Ids;

namespace FfxUe5;

// Bot: FFX's developer battle debug, as atel call 0x707D (FUN_007a81f0) applies it: a toggle sets its byte(s) in the
// Btl globals, which battles read and nothing resets in the retail game; a grant runs once and edits the save data
// (every ability, item, summon, or SP and gil).
internal static unsafe class BattleDebug
{
    // Bot: The toggles Fahrenheit's BtlDebugFlags doesn't name.
    private const nint OutputBattleInfoRva = 0xD2A90B;
    private const nint CommandSkipRva      = 0xD2A922;
    private const nint FirstStrikeRva      = 0xD2A923;

    private static BtlDebugFlags* Flags => &Globals.Battle.btl->debug;

    private static readonly Dictionary<int, Action<bool>> Toggles = new()
    {
        [BtlDbgFlagId.BTL_DBG_PLY_INVINCIBLE]       = on => Flags->invincible_ply = on,
        [BtlDbgFlagId.BTL_DBG_MON_INVINCIBLE]       = on => Flags->invincible_mon = on,
        [BtlDbgFlagId.BTL_DBG_ALL_INVINCIBLE]       = on => Flags->invincible_ply = Flags->invincible_mon = on,
        [BtlDbgFlagId.BTL_DBG_ENEMY_COMMAND_INPUT]  = on => Flags->mon_control = on,
        [BtlDbgFlagId.BTL_DBG_NO_MP_CONSUMPTION]    = on => Flags->no_mp_cost = on,
        [BtlDbgFlagId.BTL_DBG_LIMIT_ANY_TIME]       = on => Flags->always_available_overdrive = on,
        [BtlDbgFlagId.BTL_DBG_NO_DAMAGE_RNG]        = on => Flags->no_variance = on,
        [BtlDbgFlagId.BTL_DBG_NO_CRITICALS]         = on => Flags->never_crit = on,
        [BtlDbgFlagId.BTL_DBG_ALWAYS_HIT]           = on => Flags->always_hit = on,
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_CRIT]      = on => Flags->always_crit = on,
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_1]         = on => Flags->always_1_dmg = on,
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_9999]      = on => Flags->always_9999_dmg = on,
        [BtlDbgFlagId.BTL_DBG_DMG_ALWAYS_99999]     = on => Flags->always_99999_dmg = on,
        [BtlDbgFlagId.BTL_DBG_ALWAYS_RARE_DROP]     = on => Flags->always_rare_steal = on,
        [BtlDbgFlagId.BTL_DBG_100X_AP]              = on => Flags->ap_x100 = on,
        [BtlDbgFlagId.BTL_DBG_100X_GIL]             = on => Flags->gil_x100 = on,
        [BtlDbgFlagId.BTL_DBG_NO_OVERKILLS]         = on => Flags->never_overkill = on,
        [BtlDbgFlagId.BTL_DBG_PERMANENT_SENSOR]     = on => Flags->permanent_sensor = on,
        [BtlDbgFlagId.BTL_DBG_OUTPUT_BTL_INFO]      = on => FhUtil.set_at(OutputBattleInfoRva, on),
        [BtlDbgFlagId.BTL_DBG_COMMAND_SKIP]         = on => FhUtil.set_at(CommandSkipRva, on),
        [BtlDbgFlagId.BTL_DBG_FIRST_STRIKE]         = on => FhUtil.set_at(FirstStrikeRva, on),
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
        if (Toggles.TryGetValue(flag, out Action<bool>? toggle))
        {
            toggle(on);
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
