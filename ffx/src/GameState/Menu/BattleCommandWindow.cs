using System;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Finds the battle window waiting on the player's input: a command list, target picking, or a party change.
// Other lists (equipment, Mix, Yojimbo's pay) aren't covered.
internal static unsafe class BattleCommandWindow
{
    // Bot: DAT_023cc092, the top of the window stack, signed: FUN_0089bb10 resets it to -1.
    private const nint OffsetTopWindow = 0x1FCC092;

    // Bot: DAT_023cc08c, a bit per character given a turn; FFX clears it once the action is settled, and leaves the windows up.
    private const nint OffsetTurnsOpen = 0x1FCC08C;

    // Bot: FUN_0089ae20 steps a window 1 opening, 2 on top, 3 sliding in, then 4, where it calls the window's input function each frame.
    private const byte WindowHoldsInput = 4;

    // Bot: 1 where FUN_0089a860 pushed target picking in place of a command list.
    private const int OffsetPicksTargets = 0x02;

    private static readonly BtlWindowType[] CommandLists =
    [
        BtlWindowType.MAIN, BtlWindowType.BLACK_MAGIC, BtlWindowType.WHITE_MAGIC, BtlWindowType.SKILL, BtlWindowType.LIMIT,
        BtlWindowType.SUMMON, BtlWindowType.ITEM, BtlWindowType.LEFT, BtlWindowType.RIGHT, BtlWindowType.SPECIAL, BtlWindowType.USE,
    ];

    // Bot: Also while one opens over another or slides in.
    public static bool IsAnyOpen => Top() != null;

    public static BtlWindow* HoldingInput()
    {
        BtlWindow* window = TopHoldingInput();
        if (window == null || PicksTargets(window)) return null;
        return Array.IndexOf(CommandLists, window->type) < 0 ? null : window;
    }

    public static BtlWindow* PickingTarget()
    {
        BtlWindow* window = TopHoldingInput();
        return window != null && PicksTargets(window) ? window : null;
    }

    public static BtlWindow* ChangingParty()
    {
        BtlWindow* window = TopHoldingInput();
        return window != null && !PicksTargets(window) && window->type == BtlWindowType.CHANGE ? window : null;
    }

    private static BtlWindow* TopHoldingInput()
    {
        BtlWindow* window = Top();
        return window != null && window->state == WindowHoldsInput ? window : null;
    }

    private static BtlWindow* Top()
    {
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0) return null;

        if (FhUtil.get_at<uint>(OffsetTurnsOpen) == 0) return null;

        sbyte top = FhUtil.get_at<sbyte>(OffsetTopWindow);
        return top < 0 ? null : Globals.Battle.windows + top;
    }

    private static bool PicksTargets(BtlWindow* window) => ((byte*)window)[OffsetPicksTargets] != 0;
}
