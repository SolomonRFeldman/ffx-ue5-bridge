using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Keeps the 2D screens FFX and Fahrenheit tie to one window size right at every size UE5 gives FFX's window.
[FhLoad(FhGameId.FFX)]
public sealed class ScreenSizeModule : FhModule
{
    private readonly PaintedRoomScroll _paintedRoomScroll = new();
    private readonly SaveScreenLayout _saveScreenLayout = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        bool scrollHooked = _paintedRoomScroll.Install(this);
        if (!scrollHooked) _logger.Error("[screen-size] scroll hooks failed; painted rooms scroll right only at 1080p");

        bool layoutFound = _saveScreenLayout.Install();
        if (!layoutFound) _logger.Error("[screen-size] FhGui has no calc_aspect_helper; a resize breaks an open save screen's layout");

        return scrollHooked && layoutFound;
    }

    public override void render_imgui() => _saveScreenLayout.Refresh();
}
