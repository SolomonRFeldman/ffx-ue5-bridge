using System;
using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: A party member's weapon look: one weapon model, whose battle effect file holds the effects of every weapon
// FFX shows with it, and FFX's names for those weapons.
internal sealed record WeaponLook(ushort ModelId, string Owner, SortedSet<string> Names);

// Bot: Reads FFX's weapon name table (kernel w_name, at *0x011363B4) through MsWeaponName: per entry, a name and
// a model for each of the seven party members. The table names armour too; only models with a weapon effect file
// are weapon looks.
internal static unsafe class WeaponLookReader
{
    private const nint WeaponNameTableRva = 0xD363B4;

    private static readonly string[] Owners = ["Tidus", "Yuna", "Auron", "Kimahri", "Wakka", "Lulu", "Rikku"];

    public static Dictionary<ushort, WeaponLook> Read(IReadOnlySet<ushort> weaponModels)
    {
        byte* table = (byte*)FhUtil.get_at<nint>(WeaponNameTableRva);
        if (table == null) throw new InvalidOperationException("FFX has not loaded its weapon name table");

        var looks = new Dictionary<ushort, WeaponLook>();
        foreach (ExcelHeader header in ExcelHeaders.Of(table))
        {
            for (int nameId = header.index_first; nameId <= header.index_last; nameId++)
            {
                for (byte owner = 0; owner < Owners.Length; owner++)
                {
                    ushort model;
                    byte* name = FfxCall.MsWeaponName.fnptr!((ushort)nameId, owner, false, &model);
                    if (!weaponModels.Contains(model)) continue;

                    if (!looks.TryGetValue(model, out WeaponLook? look))
                        looks[model] = look = new WeaponLook(model, Owners[owner], new SortedSet<string>(StringComparer.Ordinal));
                    else if (look.Owner != Owners[owner])
                        throw new InvalidOperationException($"weapon model 0x{model:X4} is named for both {look.Owner} and {Owners[owner]}");

                    string label = name == null ? "" : FfxMenuText.Label(name);
                    if (label.Length > 0) look.Names.Add(label);
                }
            }
        }
        return looks;
    }
}
