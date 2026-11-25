using System.Collections.Generic;

namespace FfxGameHarness;

// Bot: Driving battles.
internal sealed class BattleMethods(FfxCommands ffx) : IMethodGroup
{
    public IEnumerable<HarnessMethod> Methods() =>
    [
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
