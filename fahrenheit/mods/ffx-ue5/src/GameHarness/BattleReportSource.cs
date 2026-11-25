using System;
using System.Collections.Generic;
using System.Linq;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Where a battle character's actor stands from above, in FFX's units, and its facing; X is NaN without an actor.
internal readonly record struct GroundPlace(byte Chr, float X, float Z, float Facing);

// Bot: The battle and where each of its combatants stands.
internal readonly record struct BattleReading(BattleReport Report, GroundPlace[] Places);

// Bot: Reads the battle from FFX's battle characters, its turn list and its battle windows (docs/bot/ffx-battle-state.md).
internal static unsafe class BattleReportSource
{
    // Bot: Btl.ctb_list: entries of u8 chr and u16 ctb, as FUN_0079a200 fills them.
    private const int OffsetTurnList = 0x130;
    private const int TurnEntrySize  = 4;
    private const int TurnEntries    = 32;

    // Bot: The targeting window's selection mask (FUN_0089a860 copies DAT_0133d178 there).
    private const int OffsetTargetMask = 0xD8;

    private static readonly string[] PermanentStatuses = FlagNames<StatusPermanentFlags>();
    private static readonly string[] TimedStatuses     = FlagNames<StatusTemporalFlags>();
    private static readonly string[] ExtraStatuses     = FlagNames<StatusExtraFlags>();

    public static BattleReading? Read()
    {
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0) return null;

        Chr* characters = Globals.Battle.player_characters;
        if (characters == null) return null;

        BtlWindow* targeting = BattleCommandWindow.PickingTarget();
        BtlWindow* waiting = targeting != null ? targeting : BattleCommandWindow.HoldingInput();
        if (waiting == null) waiting = BattleCommandWindow.ChangingParty();
        Combatant[] combatants = Combatants(characters);
        var report = new BattleReport(
            waiting == null ? GameHarnessLayout.NoChr : waiting->cur_chr_id,
            TurnOrder(),
            combatants,
            targeting == null ? null : *(uint*)((byte*)targeting + OffsetTargetMask),
            targeting == null ? null : TargetPickSource.Read());
        return new BattleReading(report, Places(characters, combatants));
    }

    private static byte[] TurnOrder()
    {
        byte* list = (byte*)Globals.Battle.btl + OffsetTurnList;
        var order = new List<byte>();
        for (int entry = 0; entry < TurnEntries && list[entry * TurnEntrySize] != GameHarnessLayout.NoChr; entry++)
            order.Add(list[entry * TurnEntrySize]);
        return order.ToArray();
    }

    private static Combatant[] Combatants(Chr* characters)
    {
        var fighting = new List<Combatant>();
        for (int slot = 0; slot < GameHarnessLayout.BattleChrCount; slot++)
        {
            Chr* character = characters + slot;
            if (!InFight(character, slot)) continue;

            ref ChrRam ram = ref character->ram;
            fighting.Add(new Combatant((byte)slot, FfxMenuText.Label((byte*)&character->ram.name),
                                       ram.current_hp, ram.max_hp, ram.current_mp, ram.max_mp, Statuses(character)));
        }
        return fighting.ToArray();
    }

    // Bot: A dead monster leaves in_battle but stays in the HP list, where unused monster slots aren't; the whole
    // party and every aeon are in the HP list, so only in_battle tells who fights.
    private static bool InFight(Chr* character, int slot)
        => character->in_battle != 0 || (slot >= GameHarnessLayout.FirstMonsterChr && character->in_hp_list);

    private static GroundPlace[] Places(Chr* characters, Combatant[] combatants)
    {
        var places = new GroundPlace[combatants.Length];
        for (int i = 0; i < places.Length; i++)
        {
            byte chr = combatants[i].Chr;
            Actor* actor = characters[chr].actor;
            places[i] = actor == null ? new GroundPlace(chr, float.NaN, 0, 0)
                                      : new GroundPlace(chr, actor->chr_pos_vec.X, actor->chr_pos_vec.Z, actor->chr_rotation_rad);
        }
        return places;
    }

    private static string[] Statuses(Chr* character)
    {
        ref ChrRam ram = ref character->ram;
        byte* turnsLeft = (byte*)&character->ram.status_suffer_turns_left;
        return Set(PermanentStatuses, (uint)ram.status_suffer)
            .Concat(TimedStatuses.Where((_, bit) => turnsLeft[bit] != 0))
            .Concat(Set(ExtraStatuses, (uint)ram.status_suffer_extra))
            .ToArray();
    }

    private static IEnumerable<string> Set(string[] names, uint flags) => names.Where((_, bit) => (flags & (1u << bit)) != 0);

    // Bot: Each flag's name, lowercase, indexed by its bit; Fahrenheit's status flags run from bit 0 with no gaps.
    private static string[] FlagNames<T>() where T : struct, Enum
        => Enum.GetValues<T>()
               .Where(flag => Convert.ToUInt32(flag) != 0)
               .OrderBy(flag => Convert.ToUInt32(flag))
               .Select(flag => flag.ToString().ToLowerInvariant())
               .ToArray();
}
