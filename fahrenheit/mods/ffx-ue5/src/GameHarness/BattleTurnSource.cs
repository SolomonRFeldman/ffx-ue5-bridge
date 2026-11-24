using System.Collections.Generic;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Whose turn a battle is on, and who is in the party's frontline, by the names FFX shows.
internal readonly record struct BattleTurn(string? Acting, string[] Frontline);

// Bot: Reads the battle's turn: the character the command list is open for, and the frontline party.
internal static unsafe class BattleTurnSource
{
    private const byte EmptySlot = 0xFF;

    public static BattleTurn? Read()
    {
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0) return null;

        Chr* characters = Globals.Battle.player_characters;
        if (characters == null) return null;

        BtlWindow* commands = BattleCommandWindow.HoldingInput();
        string? acting = commands == null ? null : NameOf(characters + commands->cur_chr_id);
        return new BattleTurn(acting, Frontline(characters));
    }

    private static string[] Frontline(Chr* characters)
    {
        var names = new List<string>();
        for (int slot = 0; slot < 3; slot++)
        {
            byte chr = Globals.save_data->party_frontline[slot];
            if (chr != EmptySlot) names.Add(NameOf(characters + chr));
        }
        return names.ToArray();
    }

    private static string NameOf(Chr* character) => FfxMenuText.Label((byte*)&character->ram.name);
}
