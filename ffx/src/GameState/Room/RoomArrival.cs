using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Whether the room the save names is the one FFX has set up. A jump (FUN_0088ea60) names the next room at once and
// raises the first flag, which FUN_0088e070 lowers once that room is set up; a loaded save names its room before the jump.
internal static unsafe class RoomArrival
{
    private const nint OffsetJumpPending = 0xF3084C;

    public static bool IsJumping => FhUtil.get_at<int>(OffsetJumpPending) != 0;

    public static bool IsIn => !IsJumping && *Globals.event_id is var room and not 0 && room == FfxUiRooms.CurrentRoomId;
}
