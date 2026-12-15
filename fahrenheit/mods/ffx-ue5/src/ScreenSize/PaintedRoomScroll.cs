using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: FFX scrolls a painted room to its player (FUN_0065d860) by the player's height on screen, which FUN_006526a0
// gives for a 1080-line screen whatever the window's size, against the window's own height. Scaling the first to the
// second gives every size the scroll 1080p has.
internal sealed unsafe class PaintedRoomScroll
{
    private const nint ScrollToPlayerRva   = 0x25D860;
    private const nint ProjectToScreenRva  = 0x2526A0;
    private const nint ApplicationRva      = 0x8C9CD8;
    private const int  WindowHeightOffset  = 0x270;
    private const int  ProjectionLines     = 1080;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_ScrollToPlayer(nint renderer, float* position);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate float d_ProjectToScreen(nint renderer, int* screen, float* position, int space);

    private readonly CachedCall<d_ScrollToPlayer>  _scrollToPlayer  = CachedCall<d_ScrollToPlayer>.InFfx(ScrollToPlayerRva);
    private readonly CachedCall<d_ProjectToScreen> _projectToScreen = CachedCall<d_ProjectToScreen>.InFfx(ProjectToScreenRva);

    [ThreadStatic] private static bool _scrolling;

    public bool Install(FhModule owner)
        => _projectToScreen.Hook(owner, h_project_to_screen) && _scrollToPlayer.Hook(owner, h_scroll_to_player);

    [UnmanagedCallConv(CallConvs = [typeof(CallConvThiscall)])]
    private void h_scroll_to_player(nint renderer, float* position)
    {
        _scrolling = true;
        _scrollToPlayer.Next(renderer, position);
        _scrolling = false;
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvThiscall)])]
    private float h_project_to_screen(nint renderer, int* screen, float* position, int space)
    {
        float inverseDepth = _projectToScreen.Next(renderer, screen, position, space);
        if (_scrolling) screen[1] = screen[1] * WindowHeight / ProjectionLines;
        return inverseDepth;
    }

    private static int WindowHeight => *(int*)(FhUtil.get_at<nint>(ApplicationRva) + WindowHeightOffset);
}
