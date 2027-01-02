using System;
using System.Linq;

using Fahrenheit;

namespace FfxUe5;

// Bot: Where FFX has loaded its fixed tables, once it has.
internal static class FfxTables
{
    private static readonly nint[] PointerRvas =
    [
        CommandTable.Commands.PointerRva, CommandTable.Monster1.PointerRva, CommandTable.Monster2.PointerRva,
        CommandTable.Items.PointerRva, KeyItemTable.PointerRva, GearAbilityTable.PointerRva, AbilityTable.PointerRva, .. MonsterTable.PointerRvas,
    ];

    public static bool AreLoaded => Array.TrueForAll(PointerRvas, rva => FhUtil.get_at<nint>(rva) != 0);

    public static nint[] Addresses() => PointerRvas.Select(FhUtil.get_at<nint>).ToArray();
}
