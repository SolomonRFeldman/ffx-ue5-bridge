using System;

using Fahrenheit;

namespace FfxUe5;

// Rooms to be used as UI, not backdrops
internal static class FfxUiRooms
{
    private const nint SaveDataAddress = 0xD2CA90;

    private static readonly ushort[] UiRoomIds = [382];

    private static bool _active;
    private static int _latchedGeneration;

    public static ushort CurrentRoomId => FhUtil.get_at<ushort>(SaveDataAddress);

    public static bool UiScreenActive => _active;

    public static void OnFrame(int sceneGeneration)
    {
        if (Array.IndexOf(UiRoomIds, CurrentRoomId) >= 0)
        {
            _active = true;
            _latchedGeneration = sceneGeneration;
        }
        else if (sceneGeneration != _latchedGeneration)
        {
            _active = false;
        }
    }
}
