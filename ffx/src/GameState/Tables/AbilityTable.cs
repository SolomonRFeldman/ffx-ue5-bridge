using System.Collections.Generic;
using System.Linq;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: A command FFX's menus list as an ability of these characters, once they have learned it.
internal readonly record struct ListedAbility(int Command, FfxCommandCategory Category, int FirstCharacter, int LastCharacter)
{
    public bool IsFor(int character) => character >= FirstCharacter && character <= LastCharacter;
}

// Bot: Reads what FFX's menus list as abilities, in their order (kernel st_number), as FUN_00790200 does. A row's own category is a list
// the party or the aeons share, or the id of the one character whose own it is.
internal static unsafe class AbilityTable
{
    public const nint PointerRva = 0xD2A958;

    private const int  LastOfParty      = 7;
    private const int  FirstAeon        = LastOfParty + 1;
    private const int  LastAeon         = PartySource.Characters - 1;
    private const int  FirstCommand     = 0x3000;
    private const byte OverdriveSetName = 0x48;

    public static List<ListedAbility> Read() =>
        [.. Rows().Where(row => row.type != OverdriveSetName && row.command_id >= FirstCommand).Select(Listed).OfType<ListedAbility>()];

    // Bot: The command named as a character's set of overdrives is, such as Swordplay. Null for an aeon, whose set has no name.
    public static int? OverdriveSetOf(int character)
    {
        foreach (StNumber row in Rows())
            if (row.category == character && row.type == OverdriveSetName) return row.command_id;
        return null;
    }

    private static ListedAbility? Listed(StNumber row) => row.category switch
    {
        0x40 => OfParty(row, FfxCommandCategory.Skill),
        0x41 => OfParty(row, FfxCommandCategory.Special),
        0x44 => OfParty(row, FfxCommandCategory.BlackMagic),
        0x45 => OfParty(row, FfxCommandCategory.WhiteMagic),
        0x42 => OfAeons(row, FfxCommandCategory.Skill),
        0x43 => OfAeons(row, FfxCommandCategory.Special),
        0x46 => OfAeons(row, FfxCommandCategory.BlackMagic),
        0x47 => OfAeons(row, FfxCommandCategory.WhiteMagic),
        // Bot: The aeons' overdrives are type 2. Their other types are what FFX's status screen calls a special attack.
        <= LastAeon => new(row.command_id, row.type is 0 or 2 ? FfxCommandCategory.Overdrive : FfxCommandCategory.SpecialAttack, row.category, row.category),
        _ => null,
    };

    private static ListedAbility OfParty(StNumber row, FfxCommandCategory category) => new(row.command_id, category, 0, LastOfParty);
    private static ListedAbility OfAeons(StNumber row, FfxCommandCategory category) => new(row.command_id, category, FirstAeon, LastAeon);

    private static List<StNumber> Rows()
    {
        List<StNumber> rows = [];
        nint table = FhUtil.get_at<nint>(PointerRva);
        foreach (ExcelHeader header in ExcelHeaders.Of((byte*)table))
            for (int index = header.index_first; index <= header.index_last; index++)
            {
                int text;
                rows.Add(*(StNumber*)FfxCall.MsGetExcelData.fnptr!(index, table, &text));
            }
        return rows;
    }
}
