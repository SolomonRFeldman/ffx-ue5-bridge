using System.Collections.Generic;

using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Describes the weapons and armour of chests and shops, which get their names as FFX hands them over.
internal static unsafe class OfferedGear
{
    private const ushort NoAbility    = 0;
    private const ushort EmptyAbility = 0xFF;

    public static OfferedGearRecord Of(in UnownedEquipment gear) => Of(new Equipment
    {
        flags       = gear.flags,
        owner       = gear.owner,
        type        = gear.type,
        dmg_formula = gear.dmg_formula,
        power       = gear.power,
        crit_bonus  = gear.crit_bonus,
        slot_count  = gear.slot_count,
        abilities   = gear.abilities,
    });

    public static OfferedGearRecord Of(Equipment gear)
    {
        List<int> abilities = [];
        for (int slot = 0; slot < 4; slot++)
        {
            ref ushort ability = ref gear.abilities[slot];
            if (ability == NoAbility) ability = EmptyAbility;
            if (ability != EmptyAbility) abilities.Add(ability);
        }

        ushort name = FfxCall.MsWeaponNameNum.fnptr!(&gear);
        ushort model;
        return new OfferedGearRecord(
            FfxMenuText.Label(FfxCall.MsWeaponName.fnptr!(name, gear.owner, false, &model)),
            gear.is_armor,
            gear.owner,
            gear.power,
            gear.crit_bonus,
            System.Math.Max(gear.slot_count, abilities.Count),
            abilities);
    }
}
