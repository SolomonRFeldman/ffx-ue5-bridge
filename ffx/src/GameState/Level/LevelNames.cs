using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

using Fahrenheit;

namespace FfxUe5;

// Bot: FFX's own names for its levels, "map/<area>/<folder>" for a room's and "btlmap/<area>/<folder>" for a battle's own.
internal static unsafe partial class LevelNames
{
    private const nint OffsetLevelObject = 0x8CB9D8;
    private const nint LevelName         = 0xFAF0;

    // Bot: As FUN_00783020 and FUN_00909a20 find a level's file: BattleFlag in its number says which list it is from.
    private const int BattleFlag    = 0x400;
    private const int BattleGroup   = 0x1A;
    private const int RoomGroup     = 0x13;
    private const int FilesPerLevel = 2;
    private const int WalkmeshFile  = 1;

    private static readonly Dictionary<int, string> ByNumber = [];

    [GeneratedRegex(@"/((?:map|btlmap)/[^/]+/[^/]+)/", RegexOptions.IgnoreCase)]
    private static partial Regex LevelFolder();

    // Bot: The level loaded now; "" while there is none.
    public static string ReadLoaded()
    {
        nint level = FhUtil.get_at<nint>(OffsetLevelObject);
        if (level == 0) return "";

        nint name = *(nint*)(level + LevelName) & ~(nint)1;
        return name == 0 ? "" : (Marshal.PtrToStringAnsi(name) ?? "").Trim('/');
    }

    public static string Of(int number)
    {
        if (!ByNumber.TryGetValue(number, out string? name)) ByNumber[number] = name = Find(number);
        return name;
    }

    private static string Find(int number)
    {
        int group = (number & BattleFlag) != 0 ? BattleGroup : RoomGroup;
        int file  = (number & ~BattleFlag) * FilesPerLevel + WalkmeshFile;
        return LevelFolder().Match(CdFiles.Path(group, file)) is { Success: true } folder ? folder.Groups[1].Value : "";
    }
}
