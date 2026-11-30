using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.Threading;

namespace FfxUe5;

// Bot: Which cluster (Phyre asset file) each loaded PMesh and PMeshInstance came from, e.g.
// 'chr/pc/c001/mdl/d3d11/c001.dae.phyre'. Filled by ClusterTrackingModule; read on the render path, so lock-free.
internal sealed class ClusterSourceMap
{
    public static ClusterSourceMap Shared { get; } = new();

    private readonly ConcurrentDictionary<nint, string>     _objectSource   = new();
    private readonly ConcurrentDictionary<nint, string>     _clusterPath    = new();
    private readonly ConcurrentDictionary<nint, List<nint>> _clusterObjects = new();

    private int _releaseCount;

    // Bot: How many clusters the game has released so far.
    public int ReleaseCount => Volatile.Read(ref _releaseCount);

    /// <summary>Bot: For a drawn mesh pass its PMesh: skinned actors draw per-actor PMeshInstance clones that
    /// are not cluster members, but every clone points at its cluster's PMesh.</summary>
    public bool TryGetSource(nint phyreObject, [NotNullWhen(true)] out string? clusterPath)
        => _objectSource.TryGetValue(phyreObject, out clusterPath);

    /// <summary>Bot: Every object registered from the resident cluster whose path ends with the suffix.</summary>
    public IReadOnlyList<nint> ObjectsOf(string clusterPathSuffix)
    {
        string suffix = Normalize(clusterPathSuffix);

        foreach ((nint cluster, string path) in _clusterPath)
        {
            if (!path.EndsWith(suffix, StringComparison.Ordinal)) continue;
            return _clusterObjects.TryGetValue(cluster, out List<nint>? objects) ? [.. objects] : [];
        }

        return [];
    }

    public void RecordLoad(nint cluster, string path) => _clusterPath[cluster] = Normalize(path);

    public bool TryGetPath(nint cluster, [NotNullWhen(true)] out string? path) => _clusterPath.TryGetValue(cluster, out path);

    public void RecordObjects(nint cluster, string path, List<nint> objects)
    {
        if (objects.Count == 0) return;

        foreach (nint phyreObject in objects) _objectSource[phyreObject] = path;
        _clusterObjects[cluster] = objects;
    }

    // Bot: The allocator recycles pointers, so a released cluster's objects must go or a later object is misnamed.
    public void RecordRelease(nint cluster)
    {
        Interlocked.Increment(ref _releaseCount);
        _clusterPath.TryRemove(cluster, out _);

        if (!_clusterObjects.TryRemove(cluster, out List<nint>? objects)) return;
        foreach (nint phyreObject in objects) _objectSource.TryRemove(phyreObject, out _);
    }

    // Bot: Paths arrive absolute ('host0:/...') or relative; consumers match a trailing fragment, so only
    // case and separators are settled.
    private static string Normalize(string path) => path.Replace('\\', '/').ToLowerInvariant();
}
