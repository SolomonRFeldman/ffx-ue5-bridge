namespace FfxUe5;

/// <summary>Bot: A menu waiting on the player: the cursor among its options' labels, 0-based. Window says which menu.</summary>
internal readonly record struct MenuChoice(byte Window, byte Cursor, string[] Options);

// Bot: What the menu and dialogue subsystems read, as the one menu the harness reports, the one drawn on top first.
internal static class MenuChoiceSource
{
    // Bot: The message window FFX offers New Game and Load Game in.
    private const byte TitleMessageWindow = 2;

    public static MenuChoice? Read()
        => Of(MenuModule.Lists.ReadSaveScreen())
        ?? Of(TitleMenuList.Read())
        ?? Of(MessageWindows.ReadChoice())
        ?? Of(MenuModule.Lists.ReadOthers());

    private static MenuChoice? Of(MessageChoice? choice)
        => choice is MessageChoice message ? new MenuChoice((byte)message.Window, (byte)message.Cursor, message.Options) : null;

    private static MenuChoice? Of(MenuList? list)
        => list is MenuList menu ? new MenuChoice(WindowOf(menu.Kind), (byte)menu.Cursor, menu.Options) : null;

    private static byte WindowOf(MenuListKind kind) => kind == MenuListKind.Title ? TitleMessageWindow : (byte)(kind switch
    {
        MenuListKind.MainCommands   => MenuWindow.PauseCommands,
        MenuListKind.SaveList       => MenuWindow.SaveList,
        MenuListKind.SaveConfirm    => MenuWindow.SaveConfirm,
        MenuListKind.Confirm        => MenuWindow.TkConfirm,
        MenuListKind.Popup          => MenuWindow.TkList,
        MenuListKind.BattleCommands => MenuWindow.BattleCommands,
        MenuListKind.BattleGrid     => MenuWindow.BattleGrid,
        _                           => MenuWindow.BattlePartyChange,
    });
}
