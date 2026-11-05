using System;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Reads the battle command list holding the cursor. Other lists (equipment, party changes, Mix, Yojimbo's pay)
// and target picking aren't covered.
internal static unsafe class BattleCommandChoiceSource
{
    // Bot: DAT_023cc092, the top of the window stack, signed: FUN_0089bb10 resets it to -1.
    private const nint OffsetTopWindow = 0x1FCC092;

    // Bot: FUN_0089ae20 steps a window 1 opening, 2 on top, 3 sliding in, then 4, where it calls the window's input function each frame.
    private const byte WindowHoldsInput = 4;

    // Bot: 1 where FUN_0089a860 pushed target picking in place of a command list.
    private const int OffsetPicksTargets = 0x02;

    // Bot: All shorts in FFX's reads (FUN_008a22f0), where Fahrenheit's fields are wider or narrower or missing.
    private const int OffsetColumns = 0x38;
    private const int OffsetCursor = 0x42;
    private const int OffsetCount  = 0x44;

    // Bot: Ids below this name a character through the same lookup, not a command: FUN_0079a4b0's case 0.
    private const ushort FirstCommandId = 0x1000;

    private static readonly BtlWindowType[] CommandLists =
    [
        BtlWindowType.Main, BtlWindowType.BlackMagic, BtlWindowType.WhiteMagic, BtlWindowType.Skill, BtlWindowType.Overdrive,
        BtlWindowType.Summon, BtlWindowType.Item, BtlWindowType.Left, BtlWindowType.Right, BtlWindowType.Special, BtlWindowType.Use,
    ];

    public static MenuChoice? Read()
    {
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0) return null;

        sbyte top = FhUtil.get_at<sbyte>(OffsetTopWindow);
        if (top < 0) return null;

        BtlWindow* window = Globals.Battle.windows + top;
        byte* raw = (byte*)window;
        if (window->state != WindowHoldsInput || raw[OffsetPicksTargets] != 0) return null;
        if (Array.IndexOf(CommandLists, window->type) < 0) return null;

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
