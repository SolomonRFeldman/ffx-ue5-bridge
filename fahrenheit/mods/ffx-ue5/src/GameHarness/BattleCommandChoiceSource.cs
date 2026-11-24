using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Reads the battle command list holding the cursor.
internal static unsafe class BattleCommandChoiceSource
{
    // Bot: All shorts in FFX's reads (FUN_008a22f0), where Fahrenheit's fields are wider or narrower or missing.
    private const int OffsetColumns = 0x38;
    private const int OffsetCursor = 0x42;
    private const int OffsetCount  = 0x44;

    // Bot: Ids below this name a character through the same lookup, not a command: FUN_0079a4b0's case 0.
    private const ushort FirstCommandId = 0x1000;

    public static MenuChoice? Read()
    {
        BtlWindow* window = BattleCommandWindow.HoldingInput();
        if (window == null) return null;

        byte* raw = (byte*)window;
        var labels = new string[*(short*)(raw + OffsetCount)];
        for (int i = 0; i < labels.Length; i++)
            labels[i] = CommandLabel(window->command_list[i]);

        MenuWindow kind = *(short*)(raw + OffsetColumns) > 1 ? MenuWindow.BattleGrid : MenuWindow.BattleCommands;
        return new MenuChoice((byte)kind, (byte)*(short*)(raw + OffsetCursor), labels);
    }

    private static string CommandLabel(ushort command)
    {
        if (command < FirstCommandId) return "";

        byte* textBase = null;
        Command* data = Fahrenheit.FFX.FhCall.MsGetComData.fnptr!(command, &textBase);
        return textBase == null ? "" : FfxMenuText.Label(textBase + data->name.standard.text_offset);
    }
}
