using System.Collections.Generic;

namespace FfxUe5;

// Bot: The battle characters a channel's effects involve this update, by chr, each read once.
internal sealed class InvolvedCharacters
{
    private readonly Dictionary<byte, BattleCharacter> _byChr = new();

    public IReadOnlyCollection<BattleCharacter> All => _byChr.Values;

    public void Clear() => _byChr.Clear();

    public BattleCharacter Involve(byte chr)
    {
        if (!_byChr.TryGetValue(chr, out BattleCharacter character)) _byChr[chr] = character = BattleCharacterReader.Read(chr);
        return character;
    }
}
