using System;
using System.Collections.Frozen;
using System.Collections.Generic;
using System.Threading;

namespace FfxUe5;

// Bot: The loaded room's fp entries UE5 replaces: its rules list (room, entry) pairs for every room they cover. Level
// names match ignoring case, as UE5 matches them.
internal sealed class FieldEffectSuppression
{
    private FrozenDictionary<string, FrozenSet<int>> _entriesByLevel = FrozenDictionary<string, FrozenSet<int>>.Empty;
    private string _level = "";

    private FrozenSet<int> _suppressedEntries = FrozenSet<int>.Empty;

    public bool HasRules => _entriesByLevel.Count > 0;

    // Bot: Render thread.
    public bool HasSuppressedEntries => Volatile.Read(ref _suppressedEntries).Count > 0;

    // Bot: Render thread.
    public bool IsSuppressed(int entry) => Volatile.Read(ref _suppressedEntries).Contains(entry);

    public void SetEntries(IReadOnlyDictionary<string, List<int>> entriesByLevel)
    {
        var merged = new Dictionary<string, HashSet<int>>(StringComparer.OrdinalIgnoreCase);
        foreach ((string level, List<int> entries) in entriesByLevel)
        {
            if (!merged.TryGetValue(level, out HashSet<int>? levelEntries)) merged[level] = levelEntries = new HashSet<int>();
            levelEntries.UnionWith(entries);
        }
        _entriesByLevel = merged.ToFrozenDictionary(pair => pair.Key, pair => pair.Value.ToFrozenSet(), StringComparer.OrdinalIgnoreCase);
        Resolve();
    }

    // Bot: Game thread.
    public void SetRoom(string level)
    {
        _level = level;
        Resolve();
    }

    private void Resolve()
    {
        Volatile.Write(ref _suppressedEntries, _entriesByLevel.GetValueOrDefault(_level, FrozenSet<int>.Empty));
    }
}
