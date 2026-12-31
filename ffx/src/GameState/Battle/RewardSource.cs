using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads what a battle gave, which FFX has ready as its results screen opens.
internal static unsafe class RewardSource
{
    private const ushort NoAbility = 0xFF;

    public static readonly RewardsRecord None = new(0, [], [], 0, []);

    public static RewardsRecord Read()
    {
        BtlRewardData* rewards = Globals.Battle.reward_data;
        return new RewardsRecord((int)rewards->gil, Ap(rewards), Items(rewards), rewards->key_item_count == 0 ? 0 : rewards->key_item, Gear(rewards));
    }

    // Bot: Each kill adds to get_ap_temp, which the screen counts down. get_ap is only a copy of it from earlier in the fight.
    private static List<ApReward> Ap(BtlRewardData* rewards)
    {
        ReadOnlySpan<uint> each = rewards->get_ap_temp;
        List<ApReward> ap = [];
        for (int chr = 0; chr < each.Length; chr++)
            if (each[chr] != 0) ap.Add(new ApReward(chr, (int)each[chr]));
        return ap;
    }

    private static List<ItemReward> Items(BtlRewardData* rewards)
    {
        List<ItemReward> items = [];
        for (int item = 0; item < rewards->item_count; item++) items.Add(new ItemReward(rewards->items[item], rewards->items_amounts[item]));
        return items;
    }

    private static List<GearReward> Gear(BtlRewardData* rewards)
    {
        List<GearReward> gear = [];
        foreach (Equipment piece in rewards->gear[..rewards->gear_count])
        {
            ReadOnlySpan<ushort> abilities = piece.abilities;
            ushort model;
            gear.Add(new GearReward(
                FfxMenuText.Label(FfxCall.MsWeaponName.fnptr!(piece.name_id, piece.owner, false, &model)),
                piece.owner,
                piece.is_weapon,
                piece.slot_count,
                [.. abilities.ToArray().Where(ability => ability is not (0 or NoAbility)).Select(ability => (int)ability)]));
        }
        return gear;
    }
}
