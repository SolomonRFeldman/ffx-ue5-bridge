using System.Collections.Generic;

namespace FfxUe5;

// Bot: FFX's masks of battle characters, a bit per chr.
internal static class ChrMask
{
    public static List<int> List(uint mask)
    {
        List<int> chrs = [];
        for (int chr = 0; chr < 32; chr++)
            if ((mask >> chr & 1) != 0) chrs.Add(chr);
        return chrs;
    }
}
