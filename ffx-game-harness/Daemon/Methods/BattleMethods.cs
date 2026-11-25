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

        new("close_results", MethodAccess.Drive,
            "Finish a battle that is over: waits from the killing blow or escape through FFX's results screen, pressing Cross only on pages that wait on it, until the player has control of the field again. Call it as soon as the last attack is confirmed; it fails if the fight turns out to go on. outcome: field (the player is back), dropping_gear (the inventory is full and FFX waits on which gear to drop: a list with no reader), or no_player (the screen is closed but nobody has control: a cutscene, or game over). Needs the lease.",
            [], async c => await new BattleEnd(ffx).CloseAsync(c.Ct)),
    ];
}
