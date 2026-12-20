using System;

namespace FfxUe5;

// Bot: Whether a game is in play: anywhere but before one starts, where FFX needs Start (it alone opens the title menu).
internal static class FfxPlayState
{
    // Bot: No room yet (0), the New Game / Load Game menu (23, map/titl/titl00), the title (348, map/titl/titl02) and the
    // intro credits (349, map/znkd/znkd06).
    private static readonly ushort[] PreGameRoomIds = [0, 23, 348, 349];

    public static bool InPlay => Array.IndexOf(PreGameRoomIds, FfxUiRooms.CurrentRoomId) < 0;
}
