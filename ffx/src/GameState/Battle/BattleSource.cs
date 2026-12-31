using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Reads FFX's battle as a whole (docs/bot/ffx-battle-state.md).
internal static unsafe class BattleSource
{
    // Bot: battle_state as FUN_00783020 and FUN_007917d0 step it. A fight goes back from checking for its end to being on when a
    // character still stands.
    private const byte NoBattle      = 0x00;
    private const byte Fighting      = 0x01;
    private const byte ChecksForEnd  = 0x02;
    private const byte WaitsToEnd    = 0x17;
    private const byte Decided       = 0x18;
    private const byte LastEndingStep = 0x21;

    // Bot: FUN_007917d0 treats it as the party's escape.
    private const byte ScriptedEscape = 5;

    // Bot: Btl+0x20FE, which FUN_00783e20 copies from the encounter file's section 3, byte 3. It picks deaths and stances in water.
    private const int OffsetUnderwater = 0x20FE;

    // Bot: Btl.ctb_list's entries: u8 chr, 0xFF past the last, and u16 ctb, as FUN_0079a200 fills them.
    private const int  OffsetTurnList = 0x130;
    private const int  TurnEntrySize  = 4;
    private const int  TurnEntries    = 32;
    private const byte NoEntry        = 0xFF;

    // Bot: Btl.input_cues' first: +0 the chr, +3 set once FUN_00792a90 gives them the turn.
    private const int OffsetTurnQueue = 0x1B0;
    private const int TurnGiven       = 3;

    private static readonly BattleRecord None =
        new(BattlePhase.None, BattleResult.None, BattleAmbush.None, false, "", BattleRecord.NoChr, [], []);

    public static BattleRecord Read()
    {
        Btl* battle = Globals.Battle.btl;
        BattlePhase phase = PhaseOf(battle->battle_state);
        if (phase == BattlePhase.None) return ResultsMenu.IsOpen ? None with { Phase = BattlePhase.Results, Result = ResultOf(battle) } : None;

        return new BattleRecord(
            phase,
            phase == BattlePhase.Ending ? ResultOf(battle) : BattleResult.None,
            (BattleAmbush)battle->ambush_state,
            ((byte*)battle)[OffsetUnderwater] != 0,
            Marshal.PtrToStringAnsi((nint)(&battle->field_name)) ?? "",
            phase == BattlePhase.Fighting ? TurnOf(battle) : BattleRecord.NoChr,
            phase == BattlePhase.Fighting ? TurnOrder(battle) : [],
            FrontLine(battle));
    }

    private static BattlePhase PhaseOf(byte state) => state switch
    {
        NoBattle                               => BattlePhase.None,
        Fighting or ChecksForEnd or WaitsToEnd => BattlePhase.Fighting,
        >= Decided and <= LastEndingStep       => BattlePhase.Ending,
        _                                      => BattlePhase.Starting,
    };

    private static BattleResult ResultOf(Btl* battle)
        => battle->battle_end_type == ScriptedEscape ? BattleResult.PartyEscaped : (BattleResult)battle->battle_end_type;

    private static int TurnOf(Btl* battle)
    {
        byte* first = (byte*)battle + OffsetTurnQueue;
        return battle->input_cues_size > 0 && first[TurnGiven] != 0 ? first[0] : BattleRecord.NoChr;
    }

    private static int[] TurnOrder(Btl* battle)
    {
        byte* list = (byte*)battle + OffsetTurnList;
        List<int> order = [];
        for (int entry = 0; entry < TurnEntries && list[entry * TurnEntrySize] != NoEntry; entry++) order.Add(list[entry * TurnEntrySize]);
        return [.. order];
    }

    // Bot: Btl+0x1FC5, whose places FUN_007adae0 fills as members swap.
    private static int[] FrontLine(Btl* battle)
    {
        ReadOnlySpan<byte> places = battle->__0x1FC5;
        var line = new int[places.Length];
        for (int place = 0; place < places.Length; place++) line[place] = places[place] == NoEntry ? BattleRecord.NoChr : places[place];
        return line;
    }
}
