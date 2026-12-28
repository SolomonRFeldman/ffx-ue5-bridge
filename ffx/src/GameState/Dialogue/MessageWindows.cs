using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: The choice a message window offers: the cursor among its options' labels, 0-based. Number entry, as at a safe, is one
// with a blank option for each digit.
internal readonly record struct MessageChoice(int Window, int Cursor, string[] Options, bool IsNumberEntry);

// Bot: FFX's eight message windows, for everything said on the field and in battle, notices such as an item gained included.
internal static unsafe class MessageWindows
{
    public const int Count = 8;

    // Bot: DAT_018676f0 / DAT_01868a90, per-window work and choice block pointers; FUN_008b86e0 repoints both between two banks.
    private const nint OffsetWorkTable   = 0x14676F0;
    private const nint OffsetChoiceTable = 0x1468A90;

    // Bot: Work fields. FUN_008b8560 opens a window and FUN_008b5810 starts it closing. The text is the page on show, which
    // FUN_008de370 and FUN_008de5d0 move on.
    private const int   OffsetInUse      = 0;
    private const int   OffsetOptionKind = 0x1C;
    private const int   OffsetPhase      = 0x2C;
    private const int   OffsetPage       = 0x94;
    private const short PhaseOpening     = 0;
    private const short PhaseClosing     = 3;
    private const short KindNumberEntry  = 2;

    // Bot: Block fields per FUN_008b64e0: the cursor wraps within [first, end).
    private const int  OffsetState   = 1;
    private const int  OffsetCursor  = 2;
    private const int  OffsetFirst   = 4;
    private const int  OffsetEnd     = 5;
    private const byte StateChoosing = 1;
    private const byte StateChosen   = 2;

    private static readonly nint* _workTable   = (nint*)FhUtil.ptr_at<byte>(OffsetWorkTable);
    private static readonly nint* _choiceTable = (nint*)FhUtil.ptr_at<byte>(OffsetChoiceTable);

    // Bot: The page a window shows, null while it shows none.
    public static byte* PageOf(int window)
    {
        byte* work = (byte*)_workTable[window];
        if (work == null || *(short*)(work + OffsetInUse) == 0) return null;

        return *(short*)(work + OffsetPhase) is PhaseOpening or PhaseClosing ? null : *(byte**)(work + OffsetPage);
    }

    // Bot: The choice waiting on the player.
    public static MessageChoice? ReadChoice()
    {
        for (int window = 0; window < Count; window++)
            if (StateOf(window) == StateChoosing) return ReadChoice(window);
        return null;
    }

    public static bool HasChosen(int window) => StateOf(window) == StateChosen;

    public static int CursorOf(int window)
    {
        byte* block = (byte*)_choiceTable[window];
        return (sbyte)block[OffsetCursor] - (sbyte)block[OffsetFirst];
    }

    private static byte StateOf(int window)
    {
        byte* block = (byte*)_choiceTable[window];
        return block == null ? (byte)0 : block[OffsetState];
    }

    private static MessageChoice ReadChoice(int window)
    {
        byte* block = (byte*)_choiceTable[window];
        byte* work  = (byte*)_workTable[window];
        byte* page  = *(byte**)(work + OffsetPage);
        sbyte first = (sbyte)block[OffsetFirst];
        int   count = (sbyte)block[OffsetEnd] - first;

        string[] options = page == null ? BlankOptions(count) : MessagePage.Read(window, page).Options(first, count);
        return new MessageChoice(window, CursorOf(window), options, *(short*)(work + OffsetOptionKind) == KindNumberEntry);
    }

    private static string[] BlankOptions(int count)
    {
        var options = new string[count];
        Array.Fill(options, "");
        return options;
    }
}
