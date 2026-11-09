using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

namespace FfxUe5;

// Bot: One battle/btl encounter: its name (the folder, e.g. kino02_00), the monster id in each of its monster
// slots (null where empty), and what its battle script does with effects.
internal sealed record Encounter(string Name, ushort?[] MonsterSlots, List<AtelEffectCall> ScriptCalls, bool ScriptReadable)
{
    // Bot: Battle characters 0x14-0x1B are the encounter's monster slots, in its list's order.
    public const int FirstMonsterChr = 0x14;

    public ushort? MonsterAtChr(int chr) =>
        chr - FirstMonsterChr is int slot && slot >= 0 && slot < MonsterSlots.Length ? MonsterSlots[slot] : null;
}

// Bot: Reads every battle/btl encounter file. It starts with its section count and offsets: section 0 is its
// atel script chunk, section 2 its monster list (u16 monster ids, 0x1000 | index, from +0x0C to the section's
// end, 0xFFFF for an empty slot).
internal static unsafe partial class EncounterReader
{
    private const int SectionCount       = 0x00;
    private const int Sections           = 0x04;
    private const int ScriptSection      = 0;
    private const int MonsterListSection = 2;
    private const int MonsterListIds     = 0x0C;
    private const ushort EmptySlot       = 0xFFFF;

    [GeneratedRegex(@"/battle/btl/([^/]+)/\1\.bin$", RegexOptions.IgnoreCase)]
    private static partial Regex EncounterFile();

    public static List<Encounter> Read(IEnumerable<string> files)
    {
        var encounters = new List<Encounter>();
        foreach (string path in files)
        {
            Match match = EncounterFile().Match(path);
            if (!match.Success) continue;

            byte* file = CdFiles.Read(path, out int length);
            if (file == null) continue;
            try
            {
                List<AtelEffectCall>? calls = SectionOffset(file, length, ScriptSection) is int chunk ? AtelEffectCallScanner.Scan(file, length, chunk) : null;
                encounters.Add(new Encounter(match.Groups[1].Value, MonsterSlots(file, length), calls ?? [], calls != null));
            }
            finally
            {
                NativeMemory.AlignedFree(file);
            }
        }
        return encounters;
    }

    private static ushort?[] MonsterSlots(byte* file, int length)
    {
        if (SectionOffset(file, length, MonsterListSection) is not int start) return [];

        int end = length;
        for (int section = 0; section < *(int*)(file + SectionCount); section++)
            if (SectionOffset(file, length, section) is int other && other > start && other < end) end = other;

        var slots = new List<ushort?>();
        for (int at = start + MonsterListIds; at + sizeof(ushort) <= end; at += sizeof(ushort))
        {
            ushort id = *(ushort*)(file + at);
            slots.Add(id == EmptySlot ? null : id);
        }
        return slots.ToArray();
    }

    // Bot: Null when the file has no such section.
    private static int? SectionOffset(byte* file, int length, int section)
    {
        int record = Sections + section * sizeof(int);
        if (record + sizeof(int) > length || *(int*)(file + SectionCount) <= section) return null;
        int offset = *(int*)(file + record);
        return offset <= 0 || offset >= length ? null : offset;
    }
}
