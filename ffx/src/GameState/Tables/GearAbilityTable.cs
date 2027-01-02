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

    private static readonly (FfxGearAbilityEffect Effect, Func<AutoAbilityEffectsMap, bool> IsOn)[] Effects =
    [
        (FfxGearAbilityEffect.Sensor,           map => map.has_sensor),
        (FfxGearAbilityEffect.FirstStrike,      map => map.has_first_strike),
        (FfxGearAbilityEffect.Initiative,       map => map.has_initiative),
        (FfxGearAbilityEffect.CounterAttack,    map => map.has_counter_attack),
        (FfxGearAbilityEffect.EvadeAndCounter,  map => map.has_evade_and_counter),
        (FfxGearAbilityEffect.MagicCounter,     map => map.has_magic_counter),
        (FfxGearAbilityEffect.MagicBooster,     map => map.has_magic_booster),
        (FfxGearAbilityEffect.Alchemy,          map => map.has_alchemy),
        (FfxGearAbilityEffect.AutoPotion,       map => map.has_auto_potion),
        (FfxGearAbilityEffect.AutoMed,          map => map.has_auto_med),
        (FfxGearAbilityEffect.AutoPhoenix,      map => map.has_auto_phoenix),
        (FfxGearAbilityEffect.Piercing,         map => map.has_piercing),
        (FfxGearAbilityEffect.HalfMpCost,       map => map.has_half_mp_cost),
        (FfxGearAbilityEffect.OneMpCost,        map => map.has_one_mp_cost),
        (FfxGearAbilityEffect.DoubleOverdrive,  map => map.has_double_overdrive),
        (FfxGearAbilityEffect.TripleOverdrive,  map => map.has_triple_overdrive),
        (FfxGearAbilityEffect.SosOverdrive,     map => map.has_sos_overdrive),
        (FfxGearAbilityEffect.OverdriveToAp,    map => map.has_overdrive_to_ap),
        (FfxGearAbilityEffect.DoubleAp,         map => map.has_double_ap),
        (FfxGearAbilityEffect.TripleAp,         map => map.has_triple_ap),
        (FfxGearAbilityEffect.NoAp,             map => map.has_no_ap),
        (FfxGearAbilityEffect.Pickpocket,       map => map.has_pickpocket),
        (FfxGearAbilityEffect.MasterThief,      map => map.has_master_thief),
        (FfxGearAbilityEffect.BreakHpLimit,     map => map.has_break_hp_limit),
        (FfxGearAbilityEffect.BreakMpLimit,     map => map.has_break_mp_limit),
        (FfxGearAbilityEffect.BreakDamageLimit, map => map.has_break_damage_limit),
        (FfxGearAbilityEffect.Gillionaire,      map => map.has_gillionaire),
        (FfxGearAbilityEffect.HpStroll,         map => map.has_hp_stroll),
        (FfxGearAbilityEffect.MpStroll,         map => map.has_mp_stroll),
        (FfxGearAbilityEffect.NoEncounters,     map => map.has_no_encounters),
        (FfxGearAbilityEffect.Capture,          map => map.has_capture),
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

        AutoAbilityEffectsMap effects = ability->auto_ability_effects;
        return new GearAbilityRow(
            id,
            FfxMenuText.Label((byte*)text + ability->name.standard.text_offset),
            FfxMenuText.Lines((byte*)text + ability->desc.standard.text_offset),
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
            [.. Effects.Where(each => each.IsOn(effects)).Select(each => each.Effect)]);
    }
}
