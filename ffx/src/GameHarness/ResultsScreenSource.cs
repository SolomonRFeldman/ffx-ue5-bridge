using Fahrenheit;

namespace FfxUe5;

// Bot: Reads what FFX's battle results screen is doing: its control function FUN_008ba660 runs its pages as steps.
internal static class ResultsScreenSource
{
    // Bot: DAT_01869f08. The steps that hold until Cross: the AP page, the page shown instead when nobody earned AP, and
    // the gil and items page.
    private const nint OffsetStep   = 0x1469F08;
    private const int  ApPage       = 14;
    private const int  NoApPage     = 19;
    private const int  ItemsPage    = 26;

    // Bot: The steps of the list where gear is dropped to make room, in a full inventory.
    private const int FirstGearStep = 32;
    private const int LastGearStep  = 41;

    public static ResultsScreen Read()
    {
        if (!ResultsMenu.IsOpen) return ResultsScreen.Closed;

        return FhUtil.get_at<int>(OffsetStep) switch
        {
            ApPage or NoApPage or ItemsPage          => ResultsScreen.Waiting,
            >= FirstGearStep and <= LastGearStep     => ResultsScreen.DroppingGear,
            _                                        => ResultsScreen.Animating,
        };
    }
}
