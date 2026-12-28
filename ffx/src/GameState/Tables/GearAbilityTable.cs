using System;
using System.Collections.Generic;
using System.Linq;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads the abilities weapons and armour carry (kernel a_ability), which FUN_00781d40 loads as FFX starts.
internal static unsafe class GearAbilityTable
{
    public const nint PointerRva = 0xD2A944;

    private const int IdKind = 0x8000;

    private static readonly (FfxGearTrait Trait, Func<AutoAbilityEffectsMap, bool> IsOn)[] Traits =
    [
        (FfxGearTrait.Sensor,           map => map.has_sensor),
        (FfxGearTrait.FirstStrike,      map => map.has_first_strike),
        (FfxGearTrait.Initiative,       map => map.has_initiative),
        (FfxGearTrait.CounterAttack,    map => map.has_counter_attack),
        (FfxGearTrait.EvadeAndCounter,  map => map.has_evade_and_counter),
        (FfxGearTrait.MagicCounter,     map => map.has_magic_counter),
        (FfxGearTrait.MagicBooster,     map => map.has_magic_booster),
        (FfxGearTrait.Alchemy,          map => map.has_alchemy),
        (FfxGearTrait.AutoPotion,       map => map.has_auto_potion),
        (FfxGearTrait.AutoMed,          map => map.has_auto_med),
        (FfxGearTrait.AutoPhoenix,      map => map.has_auto_phoenix),
        (FfxGearTrait.Piercing,         map => map.has_piercing),
        (FfxGearTrait.HalfMpCost,       map => map.has_half_mp_cost),
        (FfxGearTrait.OneMpCost,        map => map.has_one_mp_cost),
        (FfxGearTrait.DoubleOverdrive,  map => map.has_double_overdrive),
        (FfxGearTrait.TripleOverdrive,  map => map.has_triple_overdrive),
        (FfxGearTrait.SosOverdrive,     map => map.has_sos_overdrive),
        (FfxGearTrait.OverdriveToAp,    map => map.has_overdrive_to_ap),
        (FfxGearTrait.DoubleAp,         map => map.has_double_ap),
        (FfxGearTrait.TripleAp,         map => map.has_triple_ap),
        (FfxGearTrait.NoAp,             map => map.has_no_ap),
        (FfxGearTrait.Pickpocket,       map => map.has_pickpocket),
        (FfxGearTrait.MasterThief,      map => map.has_master_thief),
        (FfxGearTrait.BreakHpLimit,     map => map.has_break_hp_limit),
        (FfxGearTrait.BreakMpLimit,     map => map.has_break_mp_limit),
        (FfxGearTrait.BreakDamageLimit, map => map.has_break_damage_limit),
        (FfxGearTrait.Gillionaire,      map => map.has_gillionaire),
        (FfxGearTrait.HpStroll,         map => map.has_hp_stroll),
        (FfxGearTrait.MpStroll,         map => map.has_mp_stroll),
        (FfxGearTrait.NoEncounters,     map => map.has_no_encounters),
        (FfxGearTrait.Capture,          map => map.has_capture),
    ];

    public static List<GearAbilityRow> Read()
    {
        List<GearAbilityRow> rows = [];
        foreach (ExcelHeader header in ExcelHeaders.Of((byte*)FhUtil.get_at<nint>(PointerRva)))
            for (int index = header.index_first; index <= header.index_last; index++) rows.Add(Read(IdKind | index));
        return rows;
    }

    private static GearAbilityRow Read(int id)
    {
        int text;
        AutoAbility* ability = FfxCall.MsGetRomAbility.fnptr!((uint)id, &text);
        if (ability == null) throw new InvalidOperationException($"FFX has no data for gear ability 0x{id:X4}");

        AutoAbilityEffectsMap traits = ability->auto_ability_effects;
        return new GearAbilityRow(
            id,
            FfxMenuText.Label((byte*)text + ability->name.standard.text_offset),
            FfxMenuText.Lines((byte*)text + ability->desc.standard.text_offset),
            BasePrices.OfGearAbility(id),
            ability->is_sos,
            FfxTerms.Elements(ability->elem_strike),
            FfxTerms.Elements(ability->elem_absorb),
            FfxTerms.Elements(ability->elem_ignore),
            FfxTerms.Elements(ability->elem_resist),
            FfxTerms.Elements(ability->elem_weak),
            FfxTerms.Statuses(ability->status_inflict, ability->status_duration, ability->status_inflict_extra),
            FfxTerms.Statuses(ability->status_resist, extra: ability->status_resist_extra),
            FfxTerms.Statuses(ability->status_auto_permanent, ability->status_auto_temporal, ability->status_auto_extra),
            ability->stat_inc_amount,
            FfxTerms.Flagged<FfxStat>((uint)ability->stat_inc_flags),
            [.. Traits.Where(each => each.IsOn(traits)).Select(each => each.Trait)]);
    }
}
