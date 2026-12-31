using Fahrenheit;

namespace FfxUe5;

// Bot: Reads the targets FFX offers while one is picked: FUN_0089d390 steps through one list per side, whatever their
// places on screen (docs/bot/ffx-battle-state.md).
internal static unsafe class TargetPickSource
{
    // Bot: DAT_0133d180 and DAT_0133d1d4, a mask per entry, with their counts DAT_0133d17c and DAT_0133d1d0.
    private const nint OffsetParty        = 0xF3D180;
    private const nint OffsetPartyCount   = 0xF3D17C;
    private const nint OffsetEnemies      = 0xF3D1D4;
    private const nint OffsetEnemyCount   = 0xF3D1D0;

    // Bot: DAT_0133d1fc, DAT_0133d200 (0 the party) and DAT_0133d1fe (1 when the command reaches both sides).
    private const nint OffsetIndex        = 0xF3D1FC;
    private const nint OffsetOnEnemies    = 0xF3D200;
    private const nint OffsetReachesBoth  = 0xF3D1FE;

    // Bot: DAT_0112c9cd, which of FUN_0089d390's D-pad layouts the battle's script set through FUN_007a7340.
    private const nint OffsetPadLayout    = 0xD2C9CD;

    private static readonly (string Previous, string Next, string SwitchSide)[] PadLayouts =
    [
        ("DPadUp",    "DPadDown",  "DPadRight"),
        ("DPadDown",  "DPadUp",    "DPadRight"),
        ("DPadRight", "DPadLeft",  "DPadUp"),
        ("DPadLeft",  "DPadRight", "DPadUp"),
    ];

    // Bot: Null while none is picked.
    public static TargetPick? Read()
    {
        if (BattleCommandWindow.PickingTarget() == null) return null;

        (string previous, string next, string switchSide) = PadLayouts[FhUtil.get_at<byte>(OffsetPadLayout)];
        return new TargetPick(
            Entries(OffsetParty, OffsetPartyCount),
            Entries(OffsetEnemies, OffsetEnemyCount),
            FhUtil.get_at<short>(OffsetIndex),
            FhUtil.get_at<short>(OffsetOnEnemies) != 0,
            FhUtil.get_at<short>(OffsetReachesBoth) == 1,
            previous, next, switchSide);
    }

    private static uint[] Entries(nint list, nint count)
        => new System.ReadOnlySpan<uint>(FhUtil.ptr_at<uint>(list), FhUtil.get_at<short>(count)).ToArray();
}
