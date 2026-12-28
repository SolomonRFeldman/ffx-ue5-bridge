using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;

namespace FfxUe5;

// Bot: A followed battle effect's root unit: its key, its unit id when spawned, the update it spawned in, the
// characters it has drawn on, its trail and the hits FFX applied while it ran.
internal sealed class BattleEffectRoot(BattleEffectKey key, ushort id, int spawnedUpdate)
{
    public readonly record struct DrawnCopy(byte Chr, int Instance);

    public BattleEffectKey Key      { get; } = key;
    public ushort          Id       { get; } = id;
    public int             SpawnedUpdate { get; } = spawnedUpdate;
    public List<DrawnCopy> Copies   { get; } = new();
    public BattleEffectTrail? Trail { get; set; }
    public List<HitRecord> Hits { get; } = new();
}

// Bot: The followed battle effects by root unit, and which of them is running. A unit runs for the root found by
// walking its parents. Game thread only.
internal sealed unsafe class BattleEffectRoots
{
    private const int MaxDepth = 16;

    private readonly EtRunningUnit _runningUnit;
    private readonly Dictionary<nint, BattleEffectRoot> _byRoot = new();

    public BattleEffectRoots(EtRunningUnit runningUnit)
    {
        _runningUnit = runningUnit;
    }

    // Bot: Counts ReadLive calls; a root remembers the one it spawned in.
    public int Update { get; private set; }

    public int Count => _byRoot.Count;

    public void BeginUpdate() => Update++;

    public void Clear() => _byRoot.Clear();

    public void Follow(nint root, BattleEffectRoot effect) => _byRoot[root] = effect;

    public void Unfollow(nint root) => _byRoot.Remove(root);

    public Dictionary<nint, BattleEffectRoot>.Enumerator GetEnumerator() => _byRoot.GetEnumerator();

    public static bool IsLive(nint root, BattleEffectRoot effect)
        => *(nint*)root != 0 && *(ushort*)(root + EtUnit.Parent) == 0 && *(ushort*)(root + EtUnit.Id) == effect.Id;

    public bool TryGetRunning([NotNullWhen(true)] out BattleEffectRoot? effect) => TryGetRunning(out _, out effect);

    public bool TryGetRunning(out byte* unit, [NotNullWhen(true)] out BattleEffectRoot? effect)
    {
        effect = null;
        unit = null;
        if (_byRoot.Count == 0 || !_runningUnit.TryGet(out unit, out nint pool)) return false;

        byte* root = unit;
        for (int depth = 0; depth < MaxDepth; depth++)
        {
            ushort parent = *(ushort*)(root + EtUnit.Parent);
            if (parent == 0) break;
            root = (byte*)(pool + parent * EtUnit.Stride);
        }

        return _byRoot.TryGetValue((nint)root, out effect);
    }
}
