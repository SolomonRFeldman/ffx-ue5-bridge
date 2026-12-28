using System.IO;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Follows FFX's movie player, which plays one movie at a time.
internal sealed unsafe class MovieSource
{
    // Bot: DAT_00cded3c, the player, as FUN_006d9c80 sets it up. FUN_006d71b0 lowers Playing as it ends or is skipped.
    private const nint OffsetPlayer  = 0x8DED3C;
    private const int  OffsetName    = 0x4F0; // Bot: the file's whole path
    private const int  OffsetPlaying = 0x6D0;
    private const int  OffsetFrame   = 0x6D8;
    private const int  OffsetId      = 0x6DC;

    private MovieRecord _movie = new(0, false, 0, "", 0);

    public MovieRecord Read()
    {
        byte* player = (byte*)*FhUtil.ptr_at<nint>(OffsetPlayer);
        if (player == null || player[OffsetPlaying] == 0) return _movie = _movie with { Playing = false };

        int id    = *(int*)(player + OffsetId);
        int frame = *(int*)(player + OffsetFrame);
        if (_movie.Playing && _movie.Id == id) return _movie = _movie with { Frame = frame };

        return _movie = new MovieRecord(_movie.Number + 1, true, id, NameOf(player), frame);
    }

    private static string NameOf(byte* player)
        => Path.GetFileNameWithoutExtension(Marshal.PtrToStringUTF8((nint)(player + OffsetName))) ?? "";
}
