using FfxUe5;

namespace FfxGameHarness;

// Bot: FFX's state at one game tick, as the mod's game harness publishes it.
public sealed record FfxSnapshot(
    uint   Tick,
    uint   Session,
    string Level,
    ushort RoomId,
    ushort MapNo,
    ushort StoryProgress,
    int    EventId,
    bool   InBattle,
    uint   ScriptedInputTicksLeft,
    uint   ScriptedPadPolls,
    MenuChoice?  MenuChoice,
    PlayerState? Player,
    int    BattleState,
    string Steer,
    string Encounters,
    BattleTurn? Battle);

// Bot: The player-controlled actor in FFX's field units, y down. Facing and yaws are atan2(z, x) radians; Triangle is
// the walkmesh triangle under them, -1 off it. StickForwardYaw is the ground direction stick-up walks, from the
// camera; null while the camera has no ground axes.
public sealed record PlayerState(float X, float Y, float Z, float Facing, int Triangle, float? StickForwardYaw);

// Bot: A battle's turn: Acting names the character whose command list is open (null while none is), Party the frontline.
public sealed record BattleTurn(string? Acting, string[] Party);

// Bot: The menu FFX is waiting on; Cursor is 0-based into Options, the option labels. Window is a message window 0-7
// (title menu, dialogue choices) or a MenuWindow, and Menu names it.
public sealed record MenuChoice(int Window, string Menu, int Cursor, string[] Options);

internal static class MenuNames
{
    public static string Of(int window) => (MenuWindow)window switch
    {
        MenuWindow.SaveList       => "save_list",
        MenuWindow.SaveConfirm    => "save_confirm",
        MenuWindow.TkConfirm      => "confirm_box",
        MenuWindow.TkList         => "popup_list",
        MenuWindow.PauseCommands  => "pause_commands",
        MenuWindow.BattleCommands => "battle_commands",
        MenuWindow.BattleGrid     => "battle_list",
        _                         => "message",
    };
}
