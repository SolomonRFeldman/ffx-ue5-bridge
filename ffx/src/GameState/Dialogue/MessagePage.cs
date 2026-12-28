using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

using Fahrenheit;

namespace FfxUe5;

// Bot: One page of a message as the player reads it: names and numbers filled in, colours and button pictures left out.
internal readonly unsafe partial record struct MessagePage(string Decoded)
{
    // Bot: FUN_008dfd80, the character or op after this one, and FUN_008b6660, the text an op stands for in a window, such as a
    // character's name, in a buffer FFX uses again.
    private const nint RvaNext     = 0x4DFD80;
    private const nint RvaStandsFor = 0x4B6660;

    // Bot: The ops FUN_008df610 calls text of their own. A page ends at 0 to 2.
    private const byte FirstTextOp = 0x12;
    private const byte LastTextOp  = 0x23;
    private const byte LastPageEnd = 2;

    // Bot: The words before the options, each of which starts at a {CHOICE:nn}.
    public string Text => FfxMenuText.StripOps(FfxMenuText.ApartLines(FirstChoice().Split(Decoded, 2)[0]));

    public static MessagePage Read(int window, byte* page)
    {
        var next      = (delegate* unmanaged[Cdecl]<byte*, byte*>)FhUtil.ptr_at<byte>(RvaNext);
        var standsFor = (delegate* unmanaged[Cdecl]<int, byte*, byte*>)FhUtil.ptr_at<byte>(RvaStandsFor);

        var bytes = new List<byte>();
        for (byte* at = page; *at > LastPageEnd; )
        {
            byte* after = next(at);
            byte* text  = *at is >= FirstTextOp and <= LastTextOp ? standsFor(window, at) : null;
            bytes.AddRange(text == null || text == at
                ? new ReadOnlySpan<byte>(at, (int)(after - at))
                : MemoryMarshal.CreateReadOnlySpanFromNullTerminated(text));
            at = after;
        }
        return new MessagePage(FfxMenuText.Decode(CollectionsMarshal.AsSpan(bytes)));
    }

    public string[] Options(int first, int count)
    {
        var labels = new string[count];
        Array.Fill(labels, "");
        foreach (Match option in ChoiceOption().Matches(Decoded))
        {
            int index = Convert.ToInt32(option.Groups[1].Value, 16) - first;
            if (index >= 0 && index < count) labels[index] = FfxMenuText.StripOps(option.Groups[2].Value);
        }
        return labels;
    }

    [GeneratedRegex(@"\{CHOICE:[0-9A-F]{2}\}")]
    private static partial Regex FirstChoice();

    [GeneratedRegex(@"\{CHOICE:([0-9A-F]{2})\}(.*?)(?=\{CHOICE:|\{LF\}|\r|\n|$)")]
    private static partial Regex ChoiceOption();
}
