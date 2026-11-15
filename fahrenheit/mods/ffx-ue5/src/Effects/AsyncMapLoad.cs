using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: The map file FFX is loading asynchronously (FUN_00909a20 writes its CD path to 0x1934EE8), as an FFX level
// name. Leaving a battle, it names the room whose fp table is already live while the level name is still the
// battle map's, and it clears when the level name catches up (measured 2026-11-09, bsil05). The room walks and save
// loads measured went through the synchronous loader, which changes the table and the level name together; the
// field map callers of FUN_00909a20 were not seen.
internal static unsafe class AsyncMapLoad
{
    private const nint FileNameRva = 0x1534EE8;
    private const string CdRoot = "host0:/ffx/master/jppc/";
    private const string MapFile = "/bin/mapout.vpa";

    // Bot: The CD path of the pending load; "" when none is pending.
    public static string PendingPath() => Marshal.PtrToStringAnsi((nint)FhUtil.ptr_at<byte>(FileNameRva)) ?? "";

    // Bot: The level a map file's CD path names; null for a path not shaped like a map file.
    public static string? LevelOf(string path)
        => path.StartsWith(CdRoot) && path.EndsWith(MapFile) ? path[CdRoot.Length..^MapFile.Length] : null;
}
