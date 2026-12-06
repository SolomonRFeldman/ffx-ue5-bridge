using System.Collections.Generic;

namespace FfxUe5;

// Bot: The hits FFX applied for each spell cast playing, by (caster, counter). A magic DLL applies a cast's hits
// through api 0x3BC, FUN_0078d980 with the caster as attacker. Game thread only.
internal sealed class SpellCastHits
{
    private static readonly IReadOnlyList<BattleEffectHit> None = [];

    private readonly Dictionary<(byte Caster, int Counter), List<BattleEffectHit>> _byCast = new();
    private readonly List<(byte Caster, int Counter)> _ended = new();

    // Bot: The hit list of the cast attacker is playing, or null when it plays none.
    public List<BattleEffectHit>? OfCasting(byte attacker)
    {
        if (!SpellCastReader.TryGetPlaying(attacker, out int counter)) return null;

        if (!_byCast.TryGetValue((attacker, counter), out List<BattleEffectHit>? hits)) _byCast[(attacker, counter)] = hits = new();
        return hits;
    }

    public IReadOnlyList<BattleEffectHit> Of(byte caster, int counter)
        => _byCast.TryGetValue((caster, counter), out List<BattleEffectHit>? hits) ? hits : None;

    public void KeepOnly(IReadOnlyList<SpellCast> playing)
    {
        _ended.Clear();
        foreach ((byte Caster, int Counter) cast in _byCast.Keys)
        {
            bool stillPlaying = false;
            foreach (SpellCast live in playing) stillPlaying |= live.Caster == cast.Caster && live.Counter == cast.Counter;
            if (!stillPlaying) _ended.Add(cast);
        }
        foreach ((byte Caster, int Counter) cast in _ended) _byCast.Remove(cast);
    }
}
