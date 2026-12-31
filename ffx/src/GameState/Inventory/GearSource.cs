using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;
using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads the party's weapons and armour. Changing them in a battle writes the save at once.
internal sealed unsafe class GearSource
{
    private const int    Slots         = 200;
    private const byte   WornByNoOne   = 0xFF;
    private const ushort NoAbility     = 0;
    private const ushort EmptyAbility  = 0xFF;

    private readonly MemoryWatch _watch = new();

    // Bot: Null when it is as it was last read.
    public GearRecord? ReadChanged()
    {
        SaveData* save = Globals.save_data;
        var gear = new ReadOnlySpan<Equipment>(&save->equipment, Slots);
        if (!_watch.HasChanged(MemoryMarshal.AsBytes(gear))) return null;

        List<GearPieceRecord> pieces = [];
        for (int slot = 0; slot < Slots; slot++)
            if (gear[slot].exists) pieces.Add(Read(slot, gear[slot]));
        return new GearRecord(pieces);
    }

    private static GearPieceRecord Read(int slot, Equipment piece) => new(
        slot,
        FfxMenuText.Label(FfxCall.MsGetSaveWeaponName.fnptr!((uint)slot)),
        piece.is_armor,
        piece.owner,
        piece.equipped_by == WornByNoOne ? GearPieceRecord.NoOne : piece.equipped_by,
        piece.power,
        piece.crit_bonus,
        piece.slot_count,
        AbilitiesOf(piece),
        piece.is_celestial,
        piece.is_brotherhood,
        piece.is_hidden);

    private static List<int> AbilitiesOf(Equipment piece)
    {
        List<int> abilities = [];
        foreach (ushort ability in piece.abilities)
            if (ability is not (NoAbility or EmptyAbility)) abilities.Add(ability);
        return abilities;
    }
}
