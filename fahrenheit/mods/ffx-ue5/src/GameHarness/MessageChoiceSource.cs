using System;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: A choice the player is picking in a message window: the cursor among its options' labels, 0-based.</summary>
internal readonly record struct MessageChoice(byte Window, byte Cursor, string[] Options);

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

    private static readonly nint* _workTable   = (nint*)FhUtil.ptr_at<byte>(OffsetWorkTable);
    private static readonly nint* _choiceTable = (nint*)FhUtil.ptr_at<byte>(OffsetChoiceTable);

    public static MessageChoice? Read()
    {
        for (byte window = 0; window < WindowCount; window++)
        {
            byte* block = (byte*)_choiceTable[window];
            if (block == null || block[OffsetState] != StateChoosing) continue;

            sbyte first = (sbyte)block[OffsetFirst];
            sbyte end   = (sbyte)block[OffsetEnd];
            return new MessageChoice(window, (byte)((sbyte)block[OffsetCursor] - first), ReadLabels(window, first, end));
        }
        return null;
    }

    private static string[] ReadLabels(int window, int first, int end)
    {
        var labels = new string[end - first];
        Array.Fill(labels, "");

        byte* text = *(byte**)(_workTable[window] + OffsetWorkText);
        if (text == null) return labels;

        ReadOnlySpan<byte> source = MemoryMarshal.CreateReadOnlySpanFromNullTerminated(text);
        var decoded = new byte[FhEncoding.compute_decode_buffer_size(source)];
        string plain = Encoding.UTF8.GetString(decoded, 0, FhEncoding.decode(source, decoded));

        foreach (Match option in ChoiceOption().Matches(plain))
        {
            int index = Convert.ToInt32(option.Groups[1].Value, 16) - first;
            if (index >= 0 && index < labels.Length)
                labels[index] = OtherOp().Replace(option.Groups[2].Value, "").Trim();
        }
        return labels;
    }

    [GeneratedRegex(@"\{CHOICE:([0-9A-F]{2})\}(.*?)(?=\{CHOICE:|\{LF\}|\r|\n|$)")]
    private static partial Regex ChoiceOption();

    [GeneratedRegex(@"\{[A-Z_]+(:[0-9A-F]{2})*\}")]
    private static partial Regex OtherOp();
}
