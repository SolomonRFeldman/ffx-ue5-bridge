using System.Collections.Generic;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Reads everyone who can take part in the battle from FFX's battle characters: also the reserves and the aeons, as FFX can name one
// in an action before they step in.
internal static unsafe class CombatantSource
{
    private const int FirstMonsterChr = 0x14;
    private const int FirstTimed      = (int)FfxStatus.Sleep;
    private const int TimedStatuses   = (int)FfxStatus.Scan - FirstTimed;

    public static List<CombatantRecord> Read()
    {
        List<CombatantRecord> combatants = [];
        Chr* characters = Globals.Battle.player_characters;
        if (!FfxBattle.IsOn || characters == null) return combatants;

        for (int chr = 0; chr < BattleParticipantReader.ChrCount; chr++)
            if (characters[chr].in_battle != 0 || characters[chr].in_hp_list) combatants.Add(Read(characters + chr, chr));
        return combatants;
    }

    // Bot: A dead monster leaves in_battle but stays in the HP list, where unused monster slots aren't; the whole
    // party and every aeon are in the HP list, so only in_battle tells who fights.
    private static bool IsInFight(Chr* character, int chr) => character->in_battle != 0 || (chr >= FirstMonsterChr && character->in_hp_list);

    private static CombatantRecord Read(Chr* character, int chr)
    {
        ref ChrRam ram = ref character->ram;
        BattleCharacterDeath death = BattleCharacterDeathReader.Read(character);
        return new CombatantRecord(
            chr,
            IsInFight(character, chr),
            FfxMenuText.Label((byte*)&character->ram.name),
            (ushort)character->model_id,
            character->actor == null ? -1 : ActorArray.SlotOf((nint)character->actor),
            character->stat_death != 0,
            death.Overkilled,
            death.KilledBy ?? BattleRecord.NoChr,
            ram.hp,
            ram.max_hp,
            ram.mp,
            ram.max_mp,
            ram.limit_charge,
            ram.limit_charge_max,
            ram.strength,
            ram.defense,
            ram.magic,
            ram.magic_defense,
            ram.agility,
            ram.luck,
            ram.evasion,
            ram.accuracy,
            FfxTerms.Elements(ram.elem_wpn),
            FfxTerms.Elements(ram.elem_absorb),
            FfxTerms.Elements(ram.elem_ignore),
            FfxTerms.Elements(ram.elem_resist),
            FfxTerms.Elements(ram.elem_weak),
            Statuses(character));
    }

    // Bot: 254 from a spell such as Haste, 255 from gear: FFX never counts either down.
    private const byte LastsTheBattle = 254;

    private static List<StatusRecord> Statuses(Chr* character)
    {
        ref ChrRam ram = ref character->ram;
        byte* turnsLeft = (byte*)&character->ram.status_suffer_turns_left;

        List<StatusRecord> statuses = [];
        foreach (FfxStatus status in FfxTerms.Flagged<FfxStatus>((uint)ram.status_suffer)) statuses.Add(new StatusRecord(status, 0));
        for (int timed = 0; timed < TimedStatuses; timed++)
            if (turnsLeft[timed] != 0) statuses.Add(new StatusRecord((FfxStatus)(FirstTimed + timed), turnsLeft[timed] >= LastsTheBattle ? 0 : turnsLeft[timed]));
        foreach (FfxStatus status in FfxTerms.Flagged<FfxStatus>((uint)ram.status_suffer_extra, (int)FfxStatus.Scan))
            statuses.Add(new StatusRecord(status, status == FfxStatus.Doom ? ram.doom_counter : 0));
        return statuses;
    }
}
