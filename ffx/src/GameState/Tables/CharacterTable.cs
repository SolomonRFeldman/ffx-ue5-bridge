using System;
using System.Collections.Generic;

using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads the names of the party, Seymour and the aeons: the player's, or FFX's own in the game's language.
internal sealed unsafe class CharacterTable
{
    private const int NameSize   = 20;
    private const int Characters = 18;

    private byte[]? _read;

    // Bot: False when they are as they were last read.
    public bool TryReadChanged(out List<CharacterRow> rows)
    {
        rows = [];
        var names = new ReadOnlySpan<byte>(&Globals.save_data->character_names, Characters * NameSize);
        if (_read is not null && names.SequenceEqual(_read)) return false;

        _read = names.ToArray();
        for (int id = 0; id < Characters; id++) rows.Add(new CharacterRow(id, FfxMenuText.Label(FfxCall.TOGetSaveChrName.fnptr!(id))));
        return true;
    }
}
