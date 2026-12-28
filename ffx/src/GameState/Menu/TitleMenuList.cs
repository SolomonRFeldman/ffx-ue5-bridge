using System;

namespace FfxUe5;

// Bot: Reads the title screen's New Game / Load Game menu, a message window whose options FFX draws as images, leaving them
// blank.
internal static class TitleMenuList
{
    private const string TitleMenuLevel = "map/titl/titl00";
    private static readonly string[] Labels = ["New Game", "Load Game"];

    public static MenuList? Read()
        => MessageWindows.ReadChoice() is MessageChoice choice && Matches(choice) ? new MenuList(MenuListKind.Title, choice.Cursor, Labels) : null;

    public static bool Matches(MessageChoice choice)
        => choice.Options.Length == Labels.Length
        && Array.TrueForAll(choice.Options, option => option.Length == 0)
        && LevelNames.ReadLoaded() == TitleMenuLevel;
}
