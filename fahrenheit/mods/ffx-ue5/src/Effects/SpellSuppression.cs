using System.Collections.Frozen;
using System.Collections.Generic;
using System.Threading;

namespace FfxUe5;

// Bot: The magic ids UE5 replaces. A rule is global: it covers the spell whoever casts it.
internal sealed class SpellSuppression
{
    private FrozenSet<int> _magicIds = FrozenSet<int>.Empty;

    public bool HasRules => Volatile.Read(ref _magicIds).Count > 0;

    public void SetMagicIds(IReadOnlyCollection<int> magicIds) => Volatile.Write(ref _magicIds, magicIds.ToFrozenSet());

    // Bot: Game and render threads.
    public bool IsSuppressed(int magicId) => Volatile.Read(ref _magicIds).Contains(magicId);
}
