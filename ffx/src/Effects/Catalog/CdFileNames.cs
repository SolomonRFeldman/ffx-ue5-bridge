using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: FFX's CD file name table, every path its PS2-style file reads can open, such as
// host0:/ffx/master/jppc/battle/mon/_m001/m001.bin.
internal static unsafe class CdFileNames
{
    // Bot: FUN_0076d0d0 returns 0x02310C40; +0x30 is the name table: int count, int offsets[count + 1], strings.
    private const nint NameTableRva = 0x1F10C70;

    public static List<string> All()
    {
        int* table = *(int**)FhUtil.ptr_at<nint>(NameTableRva);
        if (table == null) throw new InvalidOperationException("FFX has not loaded its CD file name table");

        int count = table[0];
        var names = new List<string>(count);
        for (int i = 0; i < count; i++)
        {
            int start = table[i + 1], end = table[i + 2];
            if (end - start <= 0) continue;
            names.Add(Marshal.PtrToStringAnsi((nint)((byte*)table + start))!);
        }
        return names;
    }
}
