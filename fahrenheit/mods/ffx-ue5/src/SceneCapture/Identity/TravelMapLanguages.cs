using System;

namespace FfxUe5;

// Bot: FFX loads the airship travel map, hiku21, from another file for most game languages (FUN_00640210), with the same
// shapes and that language's words painted on its panels. No room is named for those files, so they count as hiku21.
internal static class TravelMapLanguages
{
    private const string Room = "/map/hiku/hiku21/";

    private static readonly string[] Files =
    [
        "/map/hiku/hiku22/", "/map/hiku/hiku23/", "/map/hiku/hiku24/", "/map/hiku/hiku25/", "/map/hiku/hiku26/",
        "/map/hiku/hiku27/", "/map/hiku/hiku28/", "/map/hiku/hiku29/", "/map/hiku/hiku30/",
    ];

    public static string RoomPathOf(string clusterPath)
    {
        foreach (string file in Files)
        {
            if (clusterPath.Contains(file, StringComparison.OrdinalIgnoreCase))
                return clusterPath.Replace(file, Room, StringComparison.OrdinalIgnoreCase);
        }
        return clusterPath;
    }
}
