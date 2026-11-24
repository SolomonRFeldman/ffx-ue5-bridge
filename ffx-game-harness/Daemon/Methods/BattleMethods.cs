using System.Collections.Generic;

namespace FfxGameHarness;

// Bot: Driving battles.
internal sealed class BattleMethods(FfxCommands ffx) : IMethodGroup
{
    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("pass_turn", MethodAccess.Drive,
            "Pass battle turns with Triangle on the command menu until it is the named party member's turn (snapshot's battle.acting; battle.party lists the frontline). Passing gives enemies turns, and counterattacks can end the battle. outcome: arrived or battle_over, which leaves FFX on its results screen: press Cross, a second apart, until snapshot has a player. Needs the lease.",
            [Param.Required("to", ParamType.String, "The party member, as named in battle.party")],
            async c => await new BattleTurns(ffx).PassToAsync(c.Str("to"), c.Ct)),
    ];
}
