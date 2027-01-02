using System;
using System.Collections.Generic;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

using FfxCall  = Fahrenheit.FFX.FhCall;
using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads who is in the party, where they stand in it and how they are, from the save, or from the battle while it has fighters.
internal static unsafe class PartySource
{
    public const int Characters = 18;

    private const byte NoOne = 0xFF;

    // Bot: Btl's own line-up, DAT_0112c895 and DAT_0112c8a3, which FUN_00786930 and FUN_007860b0 copy into the save.
    private const int OffsetBattleFrontline = 0x1FC5;
    private const int OffsetBattleBackline  = 0x1FD3;
    private const int FrontlinePlaces       = 3;
    private const int BacklinePlaces        = 17;

    public static PartyRecord Read()
    {
        SaveData* save = Globals.save_data;
        bool inBattle = FfxBattle.HasFighters;
        byte* battle = (byte*)Globals.Battle.btl;

        var characters = new MemberRecord[Characters];
        for (int id = 0; id < Characters; id++)
        {
            ref PlySave saved = ref save->ply_saves[id];
            characters[id] = inBattle ? InBattle(id, saved, ref Globals.Battle.player_characters[id].ram) : Saved(id, saved);
        }

        return new PartyRecord(
            Present(inBattle ? battle + OffsetBattleFrontline : (byte*)&save->party_frontline, FrontlinePlaces),
            Present(inBattle ? battle + OffsetBattleBackline : (byte*)&save->party_backline, BacklinePlaces),
            characters);
    }

    private static List<int> Present(byte* places, int count)
    {
        List<int> present = [];
        foreach (byte id in new ReadOnlySpan<byte>(places, count))
            if (id != NoOne) present.Add(id);
        return present;
    }

    private static MemberRecord Saved(int id, in PlySave saved) => new(
        id,
        saved.join,
        (int)saved.hp,
        (int)saved.max_hp,
        (int)saved.mp,
        (int)saved.max_mp,
        new StatsRecord(saved.strength, saved.defense, saved.magic, saved.magic_defense, saved.agility, saved.luck, saved.evasion, saved.accuracy),
        saved.limit_charge,
        saved.limit_charge_max,
        (FfxOverdriveMode)saved.limit_mode_index,
        (int)saved.ap,
        FfxCall.MsGetNextAP.fnptr!(id),
        saved.slv_available,
        saved.slv_spent,
        (int)saved.enemies_defeated);

    // Bot: Not current_hp and current_mp, a copy FFX works out a hit on before it lands (FUN_00789740).
    private static MemberRecord InBattle(int id, in PlySave saved, ref ChrRam fighter) => Saved(id, saved) with
    {
        Hp                  = fighter.hp,
        MaxHp               = fighter.max_hp,
        Mp                  = fighter.mp,
        MaxMp               = fighter.max_mp,
        Stats               = new StatsRecord(fighter.strength, fighter.defense, fighter.magic, fighter.magic_defense,
                                              fighter.agility, fighter.luck, fighter.evasion, fighter.accuracy),
        OverdriveCharge     = fighter.limit_charge,
        FullOverdriveCharge = fighter.limit_charge_max,
        OverdriveMode       = (FfxOverdriveMode)fighter.limit_mode_selected,
    };
}
