using System;
using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: One monster's stats as FFX has them loaded: its index (battle/mon/_mNNN) and the base its texts count from.
internal readonly unsafe struct LoadedMonster(int index, MonStats* data, byte* text)
{
    public int       Index { get; } = index;
    public MonStats* Data  { get; } = data;

    public string Name => FfxMenuText.Label(text + Data->name.text_offset);

    public string Lines(ushort offset) => FfxMenuText.Lines(text + offset);
}

// Bot: Reads the stats of every monster (kernel monster1-3), which FUN_007844c0 loads as FFX starts, in the game's language.
internal static unsafe class MonsterTable
{
    // Bot: As FFX numbers a monster's model, and Fahrenheit's MonsterId.
    private const int IdKind = 0x1000;

    public static readonly nint[] PointerRvas = [0xD2CA6C, 0xD2CA70, 0xD2CA74];

    public static List<LoadedMonster> All()
    {
        List<LoadedMonster> monsters = [];
        foreach (nint pointerRva in PointerRvas)
        {
            byte* table = (byte*)FhUtil.get_at<nint>(pointerRva);
            if (table == null) throw new InvalidOperationException($"FFX has not loaded its monster table at 0x{pointerRva:X}");

            foreach (ExcelHeader header in ExcelHeaders.Of(table))
                for (int index = header.index_first; index <= header.index_last; index++)
                {
                    int text;
                    var stats = (MonStats*)FfxCall.MsGetExcelData.fnptr!(index, (nint)table, &text);
                    monsters.Add(new LoadedMonster(index, stats, (byte*)text));
                }
        }
        return monsters;
    }

    public static List<MonsterRow> Read()
    {
        List<MonsterRow> rows = [];
        foreach (LoadedMonster monster in All()) rows.Add(RowOf(monster));
        return rows;
    }

    private static MonsterRow RowOf(LoadedMonster monster)
    {
        MonStats* stats = monster.Data;
        return new MonsterRow(
            IdKind | monster.Index,
            monster.Name,
            monster.Lines(stats->sensor_text.standard.text_offset),
            monster.Lines(stats->scan_text.standard.text_offset),
            (int)stats->hp,
            (int)stats->mp,
            (int)stats->overkill_threshold,
            stats->strength,
            stats->defense,
            stats->magic,
            stats->magic_defense,
            stats->agility,
            stats->luck,
            stats->evasion,
            stats->accuracy,
            FfxTerms.Elements(stats->elem_absorb),
            FfxTerms.Elements(stats->elem_ignore),
            FfxTerms.Elements(stats->elem_resist),
            FfxTerms.Elements(stats->elem_weak),
            FfxTerms.Statuses(stats->status_resist, extra: stats->status_resist_extra),
            FfxTerms.Statuses(stats->status_auto_permanent, stats->status_auto_temporal, stats->status_auto_extra));
    }
}
