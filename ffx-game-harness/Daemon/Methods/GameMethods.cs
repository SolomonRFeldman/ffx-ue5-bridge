using System.Collections.Generic;

namespace FfxGameHarness;

// Bot: Reading FFX's state, waiting on it, and driving it with pad input, menus, boosters, warps and
// state edits.
internal sealed class GameMethods(FfxCommands ffx, StateSetup state, RoomStateReader rooms) : IMethodGroup
{
    private const string ButtonNames = "Square, Cross, Circle, Triangle, L1, R1, L2, R2, Select, Start, L3, R3, DPadUp, DPadRight, DPadDown, DPadLeft";

    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("snapshot", MethodAccess.Open,
            "FFX's state now: tick, level (e.g. map/bsil/bsil05), room id, map number, story progress, event id, in_battle, scripted input ticks left, player (x, y, z in field units with y down, facing as atan2(z, x) radians, walkmesh triangle, stick_forward_yaw: the ground direction stick-up walks, from the camera), battle_state (FFX's raw Btl state byte), battle (null off battle: acting, the character whose turn waits on the player or null; turn_order, FFX's predicted next turns; party and enemies, each name, hp, max_hp, mp, max_mp and status, duplicate enemies numbered; targeting and can_target, who is selected and every choice while a target is being picked, else null (pick_target picks one); what an older mod build doesn't publish reads null), results (the battle results screen: closed, animating, waiting on Cross, or dropping_gear; close_results sees it through; null from an older mod build), frames (FFX's fps over the last second, with the shortest_frame_ms and longest_frame_ms between two frames in it: a wide gap is uneven pacing, a high longest a hitch; null from an older mod build), steer (walk_to's steering state), encounters (FFX's encounter booster: normal, tenfold or none), and menu_choice: the menu waiting on the player (menu: message, save_list, save_confirm, confirm_box, popup_list, pause_commands, battle_commands, battle_list or battle_party, the reserves L1 offers in battle) as a 0-based cursor into its option labels, or null. Menus with no reader also read null, though they wait on the player, such as pause submenus, shops and battle's equipment, Mix and Yojimbo screens. Works while the user plays, if they launched FFX with FFX_UE5_GAMEHARNESS=1; without it the mod's game harness is off and FFX reads as not ticking.",
            [], async c => await ffx.CurrentAsync(c.Ct)) { ReadOnly = true },

        new("hold", MethodAccess.Drive,
            $"Hold buttons and sticks for a number of game ticks (30 per second), then release; returns when done. Buttons: {ButtonNames}. Sticks are -1 to 1, 0 centred, -1 Y = pushed up. Overrides the real controller and UE5's input while held. Returns moved: how far the player walked on the ground. Prefer walk_to for getting somewhere. Needs the lease.",
            [Param.Required("ticks", ParamType.Integer),
             Param.Optional("buttons", ParamType.StringList),
             Param.Defaulted("left_x", ParamType.Number, 0),
             Param.Defaulted("left_y", ParamType.Number, 0),
             Param.Defaulted("right_x", ParamType.Number, 0),
             Param.Defaulted("right_y", ParamType.Number, 0)],
            async c => await ffx.HoldMeasuredAsync(c.List("buttons"),
                                                   new PadSticks(c.Float("left_x"), c.Float("left_y"), c.Float("right_x"), c.Float("right_y")),
                                                   c.Count("ticks"), c.Ct)),

        new("encounters", MethodAccess.Drive,
            "Set FFX's random encounter rate with its own booster (F3 on the keyboard): none, normal or tenfold. Random battles stop walk_to and take_exit, so set none once you reach the field after starting or loading, unless the test needs battles; snapshot's encounters shows the current rate. Press-driven, so only on the field with the player in control; returns the snapshot. Needs the lease.",
            [Param.Required("rate", ParamType.String)],
            async c => await ffx.SetEncountersAsync(c.Str("rate"), c.Ct)),

        new("pick_menu", MethodAccess.Drive,
            "Pick an option of the menu in snapshot's menu_choice by its label: moves the cursor there, checking each press got it closer, then presses Cross and returns the snapshot. The label matches exactly, or as part of one option; it fails, listing the options, when none or several match or no menu with a reader is waiting. Greyed-out options can't be told apart, so check the next snapshot. Needs the lease.",
            [Param.Required("label", ParamType.String, "The option's label, or a part of it only that option has")],
            async c => await new MenuPicker(ffx).PickAsync(c.Str("label"), c.Ct)),

        new("press", MethodAccess.Drive,
            "Press one button for a few ticks, then release. Needs the lease.",
            [Param.Required("button", ParamType.String), Param.Defaulted("ticks", ParamType.Integer, 3)],
            async c => await ffx.PressAsync(c.Str("button"), c.Count("ticks"), c.Ct)),

        new("release_input", MethodAccess.Drive,
            "Cancel any scripted input; the real controller and UE5 take over again. Needs the lease.",
            [], async c => await ffx.ReleaseInputAsync(c.Ct)),

        new("warp", MethodAccess.Drive,
            "Jump FFX to a room and entrance (AtelSetEventJump2). room is snapshot's room_id (not map_no), as walkmesh exits list them. Only from a loaded game, not the title screen. Follow with wait_for_level. Needs the lease.",
            [Param.Required("room", ParamType.Integer), Param.Required("entrance", ParamType.Integer), Param.Defaulted("fade", ParamType.Boolean, true)],
            async c => await ffx.WarpAsync(c.Int("room"), c.Int("entrance"), c.Bool("fade"), c.Ct)),

        new("set_state", MethodAccess.Drive,
            "Write FFX's script save variables: the story progress and flags that event scripts read to decide what a room shows (its NPCs, events, gates). Rooms read them as they load, so follow with warp to see a room in that state. variables are written offset:type=value, e.g. 0xA9A:u8=1, with the offsets event scripts' variable tables carry (FFX's save data + 0x1EC; story_progress is 0xA00, u16). The first state edit copies the auto saves aside and stopping FFX restores them, so tests don't leak into the user's saves. Returns the snapshot. Needs the lease.",
            [Param.Optional("story_progress", ParamType.Integer, "FFX's story progress, as snapshot's story_progress reads it"),
             Param.Optional("variables", ParamType.StringList, "Script save variables, each offset:type=value with types u8 i8 u16 i16 u32 i32")],
            async c => await state.SetStateAsync(c.OptInt("story_progress"), c.List("variables"), c.Ct)),

        new("room_state", MethodAccess.Drive,
            "What a room shows depends on: the script save variables its event scripts read, read from the scripts themselves. Each lists offset and type (as set_state takes them), compared (the constants scripts test it against, e.g. \">= 210\", so the story points where the room changes) and stored (what scripts set it to, \"?\" where computed: a story_progress value stored here is a story moment this room plays). A variable with elements is an array, whose indexed reads and writes aren't listed: its offset is only its first element. level is a room like map/bsil/bsil05 or bsil05, else FFX's current one. Pick values from compared, set_state them, then warp. Needs the lease (FFX reads the scripts).",
            [Param.Optional("level", ParamType.String)],
            async c => await rooms.ReadAsync(c.OptStr("level"), c.Ct)),

        new("wait_ticks", MethodAccess.Open,
            "Wait a number of FFX game ticks, then return the snapshot.",
            [Param.Required("ticks", ParamType.Integer)],
            async c => await ffx.WaitTicksAsync(c.Count("ticks"), c.Ct)) { ReadOnly = true },

        new("wait_for_level", MethodAccess.Open,
            "Wait until FFX is in a level, e.g. map/bsil/bsil05; fails with where FFX is instead after within_ticks.",
            [Param.Required("level", ParamType.String), Param.Defaulted("within_ticks", ParamType.Integer, 1800)],
            async c => await ffx.WaitForLevelAsync(c.Str("level"), c.Count("within_ticks"), c.Ct)) { ReadOnly = true },
    ];
}
