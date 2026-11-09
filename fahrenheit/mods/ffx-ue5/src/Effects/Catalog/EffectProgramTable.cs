using System.Collections.Generic;
using System.IO;

namespace FfxUe5;

// Bot: One number of a model's effect data: where its program starts, relative to the effect data, whether it
// does nothing (its first instruction frees its unit), and whether it draws a copy on each of its owner's targets.
internal sealed record EffectProgram(int EffNo, int Start, bool EndsAtOnce, bool DrawsPerTarget);

// Bot: Reads the numbers of a model's effect data (FFX's OEF2 file, unrelocated as it sits on disk). FUN_007fd7f0
// plays number n of group g from FUN_007e3810(file, 1, g), then the table's self-relative entry n; every caller
// that plays a model's own number passes group 0. FFX keeps no count: it reads the entry it is asked for. An unused
// number's entry is 0, so FFX runs the entry itself, whose 0x0000 frees the unit, and battle common has such holes
// between used numbers. The table ends where the first program starts, or earlier where an entry no longer points at
// a program (some monsters' tables are followed by other data), less the unused entries at its end.
internal static unsafe class EffectProgramTable
{
    // Bot: FUN_007e3e30 relocates the file from the header at file + file[0xF]; there, +0x04 is the group table
    // and +0x42 its count (FUN_007e3b70).
    private const int HeaderOffsetField = 0x3C;
    private const int GroupTableField   = 0x04;
    private const int GroupCountField   = 0x42;
    private const int OwnGroup          = 0;
    private const int UnusedEntry       = 0;

    // Bot: Instructions are 16-bit words: opcode in the low byte, 0x100 selects the overlay table (handlers at
    // 0xC48EC8). Op 0x00 frees the unit (FUN_0080c3f0); op 0x7F reports the effect done, then frees it
    // (FUN_0080c490).
    private const int OpcodeMask  = 0x1FF;
    private const int FreeOpcode  = 0x00;
    private const int EndOpcode   = 0x7F;

    public static List<EffectProgram> Read(byte* file, int length)
    {
        int header     = At(file, length, HeaderOffsetField);
        int groupCount = *(ushort*)(file + Checked(length, header + GroupCountField, sizeof(ushort)));
        if (groupCount <= OwnGroup) return [];

        int groupTable = header + At(file, length, header + GroupTableField);
        int table      = header + At(file, length, groupTable + OwnGroup * sizeof(int));

        var starts = new List<int>();
        int end = length;
        int used = 0;
        for (int entry = table; entry < end; entry += sizeof(int))
        {
            int relative = At(file, length, entry);
            int start = entry + relative;
            if (relative != UnusedEntry)
            {
                if (start <= table || start >= length || start % sizeof(ushort) != 0) break;
                used = starts.Count + 1;
                if (start < end) end = start;
            }
            starts.Add(start);
        }
        if (used == 0) throw new InvalidDataException($"effect number 0 starts at 0x{table + At(file, length, table):X}, which is no program in the effect data (0x{length:X} bytes)");
        starts.RemoveRange(used, starts.Count - used);

        var programs = new List<EffectProgram>(starts.Count);
        for (int effNo = 0; effNo < starts.Count; effNo++)
        {
            int start = starts[effNo];
            int opcode = *(ushort*)(file + Checked(length, start, sizeof(ushort))) & OpcodeMask;
            bool endsAtOnce = opcode is FreeOpcode or EndOpcode;
            programs.Add(new EffectProgram(effNo, start, endsAtOnce, !endsAtOnce && EffectProgramWalker.DrawsPerTarget(file, length, start)));
        }
        return programs;
    }

    private static int At(byte* file, int length, int offset) => *(int*)(file + Checked(length, offset, sizeof(int)));

    private static int Checked(int length, int offset, int size)
    {
        if (offset < 0 || offset + size > length) throw new InvalidDataException($"read at 0x{offset:X} is outside the effect data (0x{length:X} bytes)");
        return offset;
    }
}
