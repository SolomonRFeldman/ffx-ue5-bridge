using System.Collections.Generic;

namespace FfxGameHarness;

// Bot: The room's walkmesh and exits, and walking the player over them.
internal sealed class NavigationMethods(Walker walker, RoomLayout room) : IMethodGroup
{
    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("walk_to", MethodAccess.Drive,
            "Walk the player to a ground point (x, z in FFX field units, as snapshot's player and the walkmesh map give them): plans a route over the room's walkmesh and steers there, re-aiming every tick. Random battles stop walks: to stay out of them, call encounters none first (FFX's F3 booster) unless the test needs battles. A point off the walkmesh snaps to the nearest walkable one (snapped_from says so). To leave the room use take_exit instead. outcome: arrived, left_room (walked into another room), battle (a battle stopped the walk: press Cross until in_battle is false, then on through the results screens, where player is null on the map level, until player is back), interrupted (a script event took the player and handed them back in this room, e.g. a story gate turning them around: that way is closed in this story state), stuck (no progress; detail says where: pick a nearer point or another route), no_player, timed_out. Needs the lease.",
            [Param.Required("x", ParamType.Number),
             Param.Required("z", ParamType.Number),
             Param.Defaulted("max_ticks", ParamType.Integer, 900, "Give up after this many ticks"),
             Param.Defaulted("stop_on_room_change", ParamType.Boolean, true, "End the walk when FFX changes room or level")],
            async c => await walker.WalkToAsync(c.Float("x"), c.Float("z"), c.Count("max_ticks"), c.Bool("stop_on_room_change"), c.Ct)),

        new("walkmesh", MethodAccess.Open,
            "The room's walkmesh as a top-down text map to pick walk_to targets from, and its exits: '.' ground the player can walk to, ':' walkable ground they can't reach from here (another floor or a cut-off area), '#' blocked, '@' the player, '^' the way stick-up walks from there, and each exit's trigger line drawn with its mark (0-9, then A-Z). Rows are labelled with z (north up), the header with x every ten columns. exits lists them as FFX's room script holds them: index (for take_exit), mark, armed (false while the script has it switched off), leads_to (FFX room id and entrance; -1 where the script computes it, and several when it picks one by story state), line (its two ends, x and z), beyond (a point past it from where the player stands). Works while the user plays.",
            [], async c => await room.DescribeAsync(c.Ct)) { ReadOnly = true },

        new("take_exit", MethodAccess.Drive,
            "Leave the room through one of its exits (index from walkmesh's exits): walks to the exit's line over the walkmesh and straight across it, which is what makes FFX move rooms. Random battles stop it too: call encounters none first unless the test needs battles. Outcomes as walk_to; left_room is success. Needs the lease.",
            [Param.Required("exit", ParamType.Integer), Param.Defaulted("max_ticks", ParamType.Integer, 900, "Give up after this many ticks")],
            async c => await walker.TakeExitAsync(c.Int("exit"), c.Count("max_ticks"), c.Ct)),
    ];
}
