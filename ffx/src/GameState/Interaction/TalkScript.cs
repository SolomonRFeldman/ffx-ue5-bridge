using System;
using System.Collections.Generic;
using System.Linq;

using Fahrenheit;
using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: A shop a script opens. PricePercent is null when the script works it out.
internal readonly record struct ShopOpening(int Id, bool SellsGear, int? PricePercent);

// Bot: What a worker's script does when the player talks to it, from the calls it makes: the treasures it gives, by number, the
// flags it keeps that it has given them, and what it opens.
internal sealed unsafe class TalkScript
{
    public const int TalkKind = 0;

    // Bot: Give a treasure, with a message (window, treasure) or without one (treasure).
    private const ushort GiveTreasure         = 0x015B;
    private const ushort GiveTreasureSilently = 0x01A7;

    // Bot: Opens a menu: which in the high half, the shop in the low (FUN_00821750).
    private const ushort OpenMenu       = 0x401D;
    private const int    ItemShopMenu   = 0x4002;
    private const int    GearShopMenu   = 0x4004;
    private const int    SaveSphereMenu = 0x4020;

    private const ushort SetPricePercent = 0x0225;

    // Bot: DAT_00c52ad8 and DAT_00c52ae8, the entry point for each interaction kind (FUN_008763e0) of workers without a table.
    private const nint OffsetActorEntries = 0x852AD8;
    private const nint OffsetAreaEntries  = 0x852AE8;
    private const byte ActorScriptType    = 1;

    public required int[] Treasures { get; init; }
    public required ScriptFlag[] Given { get; init; }
    public required ShopOpening[] Shops { get; init; }
    public required bool OpensSave { get; init; }

    // Bot: Null for one whose entry point does nothing.
    public static TalkScript? Read(AtelBasicWorker* worker, ushort entry)
    {
        if (entry >= worker->script_header->entry_point_count) return null;

        byte* code = worker->code_ptr + worker->table_entry_points[entry];
        if (ScriptCalls.Ends((AtelOp)(*code))) return null;

        List<ScriptCall> calls = ScriptCalls.Of(worker, entry);
        ScriptCall[] gifts = [.. calls.Where(call => call.Function is GiveTreasure or GiveTreasureSilently && call.FromTop(1) is not null)];
        int[] menus = [.. calls.Where(call => call.Function == OpenMenu).Select(call => call.FromTop(1) ?? 0).Distinct()];

        return new TalkScript
        {
            Treasures = [.. gifts.Select(gift => gift.FromTop(1)!.Value).Distinct()],
            Given     = [.. gifts.Select(gift => ScriptFlag.FirstSetFrom(worker, gift.NextOffset)).OfType<ScriptFlag>().Distinct()],
            Shops     = ReadShops(calls),
            OpensSave = menus.Any(menu => menu >> 16 == SaveSphereMenu),
        };
    }

    public bool HasGiven(AtelWorkerController* controller)
    {
        foreach (ScriptFlag flag in Given)
            if (!flag.IsSet(controller)) return false;
        return Given.Length > 0;
    }

    private static ShopOpening[] ReadShops(List<ScriptCall> calls)
    {
        List<ShopOpening> openings = [];
        int? percent = ShopPrices.FullPercent;
        foreach (ScriptCall call in calls)
        {
            if (call.Function == SetPricePercent) percent = call.FromTop(1);
            if (call.Function != OpenMenu || call.FromTop(1) is not int menu || menu >> 16 is not (ItemShopMenu or GearShopMenu)) continue;
            openings.Add(new ShopOpening(menu & 0xFFFF, menu >> 16 == GearShopMenu, percent));
        }

        // Bot: A script that opens one shop at several prices picks between them as it runs.
        return [.. openings.GroupBy(shop => (shop.Id, shop.SellsGear)).Select(same => same.Distinct().Count() == 1 ? same.First() : same.First() with { PricePercent = null })];
    }

    // Bot: The entry point a kind of interaction runs now. A script can point it at another, such as an empty one once a chest is open.
    public static ushort EntryFor(AtelBasicWorker* worker, int kind)
    {
        if (worker->request_table != null) return worker->request_table[kind];

        return OwnEntryFor(worker, kind);
    }

    public static ushort OwnEntryFor(AtelBasicWorker* worker, int kind)
    {
        nint entries = (byte)worker->script_header->script_type == ActorScriptType ? OffsetActorEntries : OffsetAreaEntries;
        return FhUtil.get_at<ushort>(entries + kind * sizeof(ushort));
    }
}
