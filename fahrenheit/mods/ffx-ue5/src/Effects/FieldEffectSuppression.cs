using System.Collections.Frozen;
using System.Collections.Generic;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Resolves UE5's suppressed field effect definitions to the loaded room's fp entries. A rule is
// global: it covers every entry whose definition key matches, in whichever room is loaded.
internal sealed class FieldEffectSuppression
{
    // Bot: Game updates a level and the fp table may stay out of step before that is reported.
    private const int UpdatesToSettle = 30;

    private readonly FhLogger _logger;

    private FrozenSet<ulong> _definitions = FrozenSet<ulong>.Empty;
    private string _resolvedLevel = "";
    private int _resolvedEntryCount = -1;
    private string? _unsettledProblem;
    private int _unsettledUpdates;

    private FrozenSet<int> _suppressedEntries = FrozenSet<int>.Empty;
    private FrozenDictionary<int, ulong> _definitionBySuppressedEntry = FrozenDictionary<int, ulong>.Empty;

    public FieldEffectSuppression(FhLogger logger)
    {
        _logger = logger;
    }

    public bool HasRules => _definitions.Count > 0;

    public string ResolvedLevel => _resolvedLevel;

    // Bot: Game thread. Replaced with a new set whenever the room or the rules change.
    public FrozenSet<int> SuppressedEntries => _suppressedEntries;

    public FrozenDictionary<int, ulong> DefinitionBySuppressedEntry => _definitionBySuppressedEntry;

    // Bot: Render thread.
    public bool HasSuppressedEntries => Volatile.Read(ref _suppressedEntries).Count > 0;

    // Bot: Render thread.
    public bool IsSuppressed(int entry) => Volatile.Read(ref _suppressedEntries).Contains(entry);

    public void SetDefinitions(IReadOnlyCollection<ulong> definitions)
    {
        _definitions = definitions.ToFrozenSet();
        Resolve(_resolvedLevel, _resolvedEntryCount);
    }

    // Bot: Game thread. The level name changes before the room's fp table is live, so both are watched. Leaving
    // a battle, the room's table is live before the level name changes back, and the pending map load names it.
    public void OnGameUpdate(string levelName)
    {
        string loading = AsyncMapLoad.Level();
        string level = loading.Length > 0 ? loading : levelName;
        int entryCount = FieldParticleTable.EntryCount;
        if (level == _resolvedLevel && entryCount == _resolvedEntryCount)
        {
            if (_unsettledProblem != null && ++_unsettledUpdates == UpdatesToSettle) _logger.Error(_unsettledProblem);
            return;
        }
        Resolve(level, entryCount);
    }

    private void Resolve(string level, int entryCount)
    {
        _resolvedLevel = level;
        _resolvedEntryCount = entryCount;
        _unsettledProblem = null;
        _unsettledUpdates = 0;
        _definitionBySuppressedEntry = SuppressedEntriesOf(level, entryCount);
        Volatile.Write(ref _suppressedEntries, _definitionBySuppressedEntry.Keys.ToFrozenSet());
    }

    private FrozenDictionary<int, ulong> SuppressedEntriesOf(string level, int entryCount)
    {
        if (_definitions.Count == 0 || entryCount == 0) return FrozenDictionary<int, ulong>.Empty;

        if (!FfxFieldEffectDefinitions.TryGetEntries(level, out ulong[] definitionByEntry))
        {
            _unsettledProblem = $"[field-effects] {level} runs {entryCount} field effects but has no definition table; none suppressed.";
            return FrozenDictionary<int, ulong>.Empty;
        }
        if (definitionByEntry.Length != entryCount)
        {
            _unsettledProblem = $"[field-effects] {level} runs {entryCount} field effects, its definition table has " +
                                $"{definitionByEntry.Length}; none suppressed.";
            return FrozenDictionary<int, ulong>.Empty;
        }

        var suppressed = new Dictionary<int, ulong>();
        for (int entry = 0; entry < definitionByEntry.Length; entry++)
        {
            if (_definitions.Contains(definitionByEntry[entry])) suppressed.Add(entry, definitionByEntry[entry]);
        }

        _logger.Info($"[field-effects] {level}: {suppressed.Count} of {entryCount} field effects suppressed.");
        return suppressed.ToFrozenDictionary();
    }
}
