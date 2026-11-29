using System.Collections.Generic;

namespace FfxGameHarness;

// Bot: Starting and driving battles.
internal sealed class BattleMethods(FfxCommands ffx, StateSetup state) : IMethodGroup
{
    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("start_battle", MethodAccess.Drive,
            "Start any battle from the field, as event scripts do: FFX fades into it and the call returns the snapshot once a party member's command menu takes input. encounter is Fahrenheit's BtlId name (fahrenheit-src/src/core/ffx/ids/btl.cs) with or without BTL_, e.g. bsil05_00, kino03_10, or the id in hex (field << 16 | encounter). The party is the save's. It fails if a battle already runs, or FFX doesn't queue it (unknown encounter, or a scene that locks battles). Needs the lease.",
            [Param.Required("encounter", ParamType.String),
             Param.Defaulted("transition", ParamType.Integer, 0, "FFX's screen transition into the battle; event scripts pass 0, sometimes 1")],
            async c => await state.StartBattleAsync(c.Str("encounter"), c.Count("transition"), c.Ct)),

        new("battle_debug", MethodAccess.Drive,
            "Turn one of FFX's developer battle debug flags on or off (Fahrenheit's BtlDbgFlagId, without BTL_DBG_). Toggles hold until turned off: ply_invincible, mon_invincible, all_invincible, no_mp_consumption, limit_any_time, always_hit, dmg_always_9999, command_skip, first_strike and more. Grants run once and change the save data: full_commands (every party member learns every ability, so any spell can be cast), full_summons, full_items, full_sp_gil. The auto saves are copied aside first and restored when FFX stops. Works on the field or in battle. Needs the lease.",
            [Param.Required("flag", ParamType.String),
             Param.Defaulted("on", ParamType.Boolean, true)],
            async c => await state.SetBattleDebugAsync(c.Str("flag"), c.Bool("on"), c.Ct)),

        new("pass_turn", MethodAccess.Drive,
            "Pass battle turns with Triangle on the command menu until it is the named party member's turn (snapshot's battle.acting). Passing gives enemies turns, and counterattacks can end the battle. outcome: arrived or battle_over, which leaves FFX on its results screen: call close_results. Needs the lease.",
            [Param.Required("to", ParamType.String, "The party member, as named in battle.party")],
            async c => await new BattleTurns(ffx).PassToAsync(c.Str("to"), c.Ct)),

        new("switch_member", MethodAccess.Drive,
            "Switch a reserve party member in for the one whose turn it is: opens FFX's list with L1 on the command menu, picks them, and returns the snapshot once their command menu takes input. They act straight away, so it costs no turn. It fails, back on the command menu, listing the reserves when the name isn't one, and when FFX refuses them (KO'd). Needs the lease.",
            [Param.Required("name", ParamType.String, "The reserve to bring in")],
            async c => await new PartySwitcher(ffx).SwitchInAsync(c.Str("name"), c.Ct)),

        new("pick_target", MethodAccess.Drive,
            "Pick the target of the battle command just chosen, by its name in snapshot's battle (party or enemies): moves FFX's target cursor there, checking each press, then presses Cross and returns the snapshot. battle.can_target lists the choices; a command that hits a group takes any of its members' names. It fails, listing the choices, when the command can't reach that fighter, or when no target is being picked: choose the command with pick_menu first. Needs the lease.",
            [Param.Required("name", ParamType.String, "The fighter, as named in battle"),
             Param.Defaulted("confirm", ParamType.Boolean, true, "Press Cross once there; false leaves the cursor on them")],
            async c => await new TargetPicker(ffx).PickAsync(c.Str("name"), c.Bool("confirm"), c.Ct)),

        new("close_results", MethodAccess.Drive,
            "Finish a battle that is over: waits from the killing blow or escape through FFX's results screen, pressing Cross only on pages that wait on it, until the player has control of the field again. Call it as soon as the last attack is confirmed; it fails if the fight turns out to go on. outcome: field (the player is back), dropping_gear (the inventory is full and FFX waits on which gear to drop: a list with no reader), or no_player (the screen is closed but nobody has control: a cutscene, or game over). Needs the lease.",
            [], async c => await new BattleEnd(ffx).CloseAsync(c.Ct)),
    ];
}
