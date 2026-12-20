using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: One monster: its index (battle/mon/_mNNN), FFX's name for it, its own model (chr/mon/mNNN, whose effect
// data its effects play from), the model its stats name, and what its battle script does with its effects.
internal sealed record Monster(int Index, string Name, ushort ModelId, ushort StatsModelId, List<AtelEffectCall> ScriptCalls, bool ScriptReadable);

// Bot: Reads every monster FFX has: name from its localized stats (kernel monster1-3, FUN_00783680 fills a battle
// character's name the same way), and its battle script from its battle/mon file. Its model is its own number:
// FUN_0079a440 sets chr+4, the model FUN_007839b0 loads, to 0x1000 | index; the stats' model only goes to chr+8
// (FUN_0079b4f0).
internal static unsafe class MonsterReader
{
    // Bot: FUN_007844c0 loads kernel monster1, monster2 and monster3 once, into the three pointers.
    private const nint LoadMonsterTablesRva = 0x3844C0;
    private static readonly nint[] MonsterTableRvas = [0xD2CA6C, 0xD2CA70, 0xD2CA74];

    // Bot: A monster file starts with its section count and offsets; section 1 is its atel script chunk
    // (FUN_00783b00 sets chr+0xF78 from it).
    private const int ScriptChunkOffset = 4;
    private const int MonsterModelKind = 1;

    private static FhCallHandle<d_LoadMonsterTables> LoadMonsterTables => new(new FhCallLocation("FFX.exe", LoadMonsterTablesRva));

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_LoadMonsterTables();

    public static List<Monster> Read(IReadOnlyDictionary<int, string> filesByIndex)
    {
        LoadMonsterTables.fnptr!();

        var monsters = new List<Monster>();
        foreach (nint tableRva in MonsterTableRvas)
        {
            byte* table = (byte*)FhUtil.get_at<nint>(tableRva);
            if (table == null) throw new InvalidOperationException($"FFX did not load the monster table at 0x{tableRva:X}");

            foreach (ExcelHeader header in ExcelHeaders.Of(table))
            {
                for (int index = header.index_first; index <= header.index_last; index++)
                {
                    int textBase;
                    MonStats* stats = (MonStats*)FfxCall.MsGetExcelData.fnptr!(index, (nint)table, &textBase);
                    string name = FfxMenuText.Label((byte*)(textBase + stats->name.text_offset));

                    List<AtelEffectCall>? calls = filesByIndex.TryGetValue(index, out string? path) ? ScanScript(path) : null;
                    monsters.Add(new Monster(index, name, (ushort)(MonsterModelKind << 12 | index), stats->model_idx, calls ?? [], calls != null));
                }
            }
        }
        return monsters;
    }

    private static List<AtelEffectCall>? ScanScript(string path)
    {
        byte* file = CdFiles.Read(path, out int length);
        if (file == null) return null;
        try
        {
            return length < ScriptChunkOffset + sizeof(int) ? null : AtelEffectCallScanner.Scan(file, length, *(int*)(file + ScriptChunkOffset));
        }
        finally
        {
            NativeMemory.AlignedFree(file);
        }
    }
}
