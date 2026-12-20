using System;
using System.Linq;
using System.Text.RegularExpressions;
using Fahrenheit;

namespace FfxUe5;

// Bot: Reads the message-window choice being picked, e.g. the title menu or a dialogue choice.
internal static unsafe partial class MessageChoiceSource
{
    // Bot: DAT_018676f0 / DAT_01868a90, per-window work and choice block pointers; FUN_008b86e0 repoints both between two banks.
    private const nint OffsetWorkTable   = 0x14676F0;
    private const nint OffsetChoiceTable = 0x1468A90;
    private const int  WindowCount       = 8;

    // Bot: The window's text, which FUN_008b9a60 lays out; each option starts at a {CHOICE:nn} op.
    private const int OffsetWorkText = 0x94;

    // Bot: Block fields per FUN_008b64e0: the cursor wraps within [first, end).
    private const int  OffsetState   = 1;
    private const int  OffsetCursor  = 2;
    private const int  OffsetFirst   = 4;
    private const int  OffsetEnd     = 5;
    private const byte StateChoosing = 1;

    // Bot: FFX draws these two as images, leaving their options blank.
    private const string   TitleMenuLevel  = "map/titl/titl00";
    private static readonly string[] TitleMenuLabels = ["New Game", "Load Game"];

    private static readonly nint* _workTable   = (nint*)FhUtil.ptr_at<byte>(OffsetWorkTable);
    private static readonly nint* _choiceTable = (nint*)FhUtil.ptr_at<byte>(OffsetChoiceTable);

    public static MenuChoice? Read()
    {
        for (byte window = 0; window < WindowCount; window++)
        {
            byte* block = (byte*)_choiceTable[window];
            if (block == null || block[OffsetState] != StateChoosing) continue;

            sbyte first = (sbyte)block[OffsetFirst];
            sbyte end   = (sbyte)block[OffsetEnd];
            return new MenuChoice(window, (byte)((sbyte)block[OffsetCursor] - first), ReadLabels(window, first, end));
        }
        return null;
    }

    private static string[] ReadLabels(int window, int first, int end)
    {
        var labels = new string[end - first];
        Array.Fill(labels, "");

        byte* text = *(byte**)(_workTable[window] + OffsetWorkText);
        if (text == null) return labels;

        foreach (Match option in ChoiceOption().Matches(FfxMenuText.Decode(text)))
        {
            int index = Convert.ToInt32(option.Groups[1].Value, 16) - first;
            if (index >= 0 && index < labels.Length)
                labels[index] = FfxMenuText.StripOps(option.Groups[2].Value);
        }

        bool drawnAsImages = labels.Length == TitleMenuLabels.Length && labels.All(label => label.Length == 0);
        return drawnAsImages && SceneIdentitySource.ReadLevelName() == TitleMenuLevel ? TitleMenuLabels : labels;
    }

    [GeneratedRegex(@"\{CHOICE:([0-9A-F]{2})\}(.*?)(?=\{CHOICE:|\{LF\}|\r|\n|$)")]
    private static partial Regex ChoiceOption();
}
