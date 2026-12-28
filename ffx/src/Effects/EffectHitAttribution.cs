using System;
using System.Collections.Generic;

namespace FfxUe5;

// Bot: Keeps each hit FFX applies for the followed battle effects and the spell cast it belongs to.
internal sealed class EffectHitAttribution
{
    private readonly BattleEffectRoots _roots;
    private readonly SpellCastHits _spellHits;
    private readonly List<BattleEffectRoot> _hitOwners = [];
    private List<HitRecord>? _castHits;

    public EffectHitAttribution(BattleEffectRoots roots, SpellCastHits spellHits)
    {
        _roots     = roots;
        _spellHits = spellHits;
    }

    public void Listen()
    {
        BattleHits.Applying += FindOwners;
        BattleHits.Applied  += Attribute;
    }

    // Bot: Poison and regen belong to no effect, though one may run as they hurt.
    private void Attribute(HitRecord hit)
    {
        if (hit.Cause != HitCause.Command) return;

        foreach (BattleEffectRoot effect in _hitOwners) effect.Hits.Add(hit);
        _castHits?.Add(hit);
    }

    // Bot: From inside an effect (ET op 0x22, skills and spells), a hit is the running one's. Otherwise, as for a normal attack,
    // whose hit FUN_007b7680 applies right after starting the hit effect, it is every followed effect's started this update whose
    // owner is that attacker and whose targets include that character. An older effect may keep its owner slot (a status aura) and
    // would collect later attacks' hits.
    private void FindOwners(int attacker, int target)
    {
        _castHits = (uint)attacker < BattleParticipantReader.ChrCount ? _spellHits.OfCasting((byte)attacker) : null;
        _hitOwners.Clear();
        if (_roots.TryGetRunning(out BattleEffectRoot? running))
        {
            _hitOwners.Add(running);
            return;
        }
        foreach ((nint root, BattleEffectRoot effect) in _roots)
        {
            if (effect.SpawnedUpdate != _roots.Update || !BattleEffectRoots.IsLive(root, effect)) continue;
            BattleEffectOwner owner = BattleEffectOwnerReader.Read(root);
            if (owner.Attacker == attacker && Array.IndexOf(owner.Targets, (byte)target) >= 0) _hitOwners.Add(effect);
        }
    }
}
