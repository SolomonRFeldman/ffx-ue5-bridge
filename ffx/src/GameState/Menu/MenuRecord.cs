namespace FfxUe5;

// Bot: The channel ffx.menu. Open is every menu FFX has open; List the one waiting on the player, of kind None when no list the
// mod can read does, as in most screens of the main menu.
internal readonly record struct MenuRecord(FfxMenu[] Open, MenuList List, bool HudShown);

internal enum FfxMenu : byte
{
    Title,
    Main,
    Save,
    Battle,
    Other, // Bot: a screen FFX opens as it does the main menu, such as a shop or naming an aeon
}

// Bot: A list waiting on the player: the cursor among its options' labels, 0-based.
internal readonly record struct MenuList(MenuListKind Kind, int Cursor, string[] Options)
{
    public static MenuList None { get; } = new(MenuListKind.None, 0, []);
}

internal enum MenuListKind : byte
{
    None,
    Title,
    MainCommands,
    SaveList,
    SaveConfirm,
    Confirm,
    Popup,
    BattleCommands,
    BattleGrid, // Bot: a battle list two columns wide (magic, items)
    PartyChange,
}
