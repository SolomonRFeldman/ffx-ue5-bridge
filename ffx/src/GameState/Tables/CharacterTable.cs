using System;
using System.Collections.Generic;

using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads the names of the party, Seymour and the aeons, the player's or FFX's own in the game's language, and of their overdrives.
internal sealed unsafe class CharacterTable
{
    private const int NameSize   = 20;
    private const int Characters = 18;

    private readonly MemoryWatch _names = new();

    // Bot: False when they are as they were last read.
    public bool TryReadChanged(out List<CharacterRow> rows)
    {
        rows = [];
        var names = new ReadOnlySpan<byte>(&Globals.save_data->character_names, Characters * NameSize);
        if (!_names.HasChanged(names)) return false;

        for (int id = 0; id < Characters; id++) rows.Add(new CharacterRow(id, FfxMenuText.Label(FfxCall.TOGetSaveChrName.fnptr!(id)), OverdriveNameOf(id)));
        return true;
    }

    private static string OverdriveNameOf(int id) =>
        AbilityTable.OverdriveSetOf(id) is int set ? CommandTables.Read(CommandTable.Commands, set).Name : string.Empty;
}
