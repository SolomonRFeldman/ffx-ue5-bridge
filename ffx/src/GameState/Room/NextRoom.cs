using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

using Fahrenheit;

namespace FfxUe5;

// Bot: The channel ffx.room.next: the room FFX is on its way to, from as soon as it sets off, NoRoom while it is in one.
// LevelName is "" when the room's event file names no level.
internal readonly record struct NextRoomRecord(int Id, string LevelName)
{
    public const int NoRoom = -1;
}

// Bot: Works out the level of the room FFX is jumping to. Its number is inside the room's event file, which FFX has yet to load, so
// it comes from the file's name: bsil0500.ebp plays on map/bsil/bsil05. A few scenes play on another room's level.
internal static unsafe partial class NextRoom
{
    private const nint RvaHasOwnEventFile = 0x27AB50; // Bot: FUN_0067ab50(room), true for the rooms the remaster added
    private const nint RvaOwnEventFile    = 0x27AAC0; // Bot: FUN_0067aac0(room)

    // Bot: As FUN_00872ef0 finds a room's event file.
    private const int EventGroup   = 0xC;
    private const int FilesPerRoom = 0x12;

    private static NextRoomRecord _next = new(NextRoomRecord.NoRoom, "");

    [GeneratedRegex(@"/event/obj/[^/]+/(([a-z]{4})\d{2})\d{2}/", RegexOptions.IgnoreCase)]
    private static partial Regex EventFolder();

    public static NextRoomRecord Read()
    {
        int room = RoomArrival.IsIn || FfxUiRooms.CurrentRoomId == 0 ? NextRoomRecord.NoRoom : FfxUiRooms.CurrentRoomId;
        if (room != _next.Id) _next = new NextRoomRecord(room, room == NextRoomRecord.NoRoom ? "" : LevelOf(room));
        return _next;
    }

    private static string LevelOf(int room)
    {
        bool ownFile = ((delegate* unmanaged[Cdecl]<int, int>)FhUtil.ptr_at<byte>(RvaHasOwnEventFile))(room) != 0;
        string path = ownFile
            ? Marshal.PtrToStringAnsi(((delegate* unmanaged[Cdecl]<int, nint>)FhUtil.ptr_at<byte>(RvaOwnEventFile))(room)) ?? ""
            : CdFiles.Path(EventGroup, room * FilesPerRoom);

        Match folder = EventFolder().Match(path);
        return folder.Success ? $"map/{folder.Groups[2].Value}/{folder.Groups[1].Value}" : "";
    }
}
