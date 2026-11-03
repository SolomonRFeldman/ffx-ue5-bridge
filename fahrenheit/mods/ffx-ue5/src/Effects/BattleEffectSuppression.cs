using System;
using System.Collections.Frozen;
using System.Collections.Generic;
using System.Threading;

namespace FfxUe5;

// Bot: The rule keys UE5's enabled battle effect rules list, packed. An effect is hidden when any covers it; UE5 spawns
// every covering rule's stand-in.
internal sealed class BattleEffectSuppression
{
    private FrozenSet<int> _ruleKeys = FrozenSet<int>.Empty;

    public bool HasRules => Volatile.Read(ref _ruleKeys).Count > 0;

    public void Set(IReadOnlyCollection<int> ruleKeys) => Volatile.Write(ref _ruleKeys, ruleKeys.ToFrozenSet());

    // Bot: Game and render threads.
    public bool IsSuppressed(int packedEffect)
    {
        FrozenSet<int> ruleKeys = Volatile.Read(ref _ruleKeys);
        if (ruleKeys.Count == 0) return false;

        Span<int> keys = stackalloc int[BattleEffectKey.MaxRuleKeys];
        int count = BattleEffectKey.Unpack(packedEffect).RuleKeys(keys);
        for (int i = 0; i < count; i++)
        {
            if (ruleKeys.Contains(keys[i])) return true;
        }
        return false;
    }
}
