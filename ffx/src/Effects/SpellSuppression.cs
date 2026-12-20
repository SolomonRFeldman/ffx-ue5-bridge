using System.Collections.Frozen;
using System.Collections.Generic;
using System.Threading;

namespace FfxUe5;

// Bot: Spells' magic ids UE5 replaces. A rule is global: it covers the spell whoever casts it.
internal sealed class SpellSuppression
{
    private FrozenSet<int> _ids = FrozenSet<int>.Empty;

    public bool HasRules => Volatile.Read(ref _ids).Count > 0;

    public void Set(IReadOnlyCollection<int> ids) => Volatile.Write(ref _ids, ids.ToFrozenSet());

    // Bot: Game and render threads.
    public bool IsSuppressed(int id) => Volatile.Read(ref _ids).Contains(id);
}
