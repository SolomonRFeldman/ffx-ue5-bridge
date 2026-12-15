using System;
using System.Collections.Frozen;
using System.Collections.Generic;
using System.Linq;
using System.Threading;

using Fahrenheit;

using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: The asset a PMesh came from, and the segments its draw commands name. The cluster path is the
// identity; the shape name is only what the mesh was exported as.
internal readonly record struct MeshAsset(string Cluster, string Shape, nint[] Segments);

// Bot: Decides which PMesh segments are suppressed. A draw is identified by the segment its own draw
// command names, never by its buffers: dynamic meshes draw from a vertex buffer shared with effects.
// The game thread owns all of it; draws, on FFX's D3D thread, read only the published set of suppressed
// segments, which is replaced whole and never changed.
internal sealed unsafe class MeshGeometryIdentity
{
    private const int MeshSegmentsOffset = 0x00; // PMesh::m_meshSegments

    private const int MaxReportsPerKind = 4;

    private readonly FhLogger _logger;
    private readonly PhyreLayout _layout;

    private readonly Dictionary<nint, MeshAsset> _assetByMesh = new();

    private readonly List<(string Cluster, string Shape)> _suppressionEntries = new();
    private readonly HashSet<nint> _suppressedMeshes = new();

    private FrozenSet<nint> _suppressedSegments = FrozenSet<nint>.Empty;

    private long _unreadableMeshes;

    public MeshGeometryIdentity(FhLogger logger)
    {
        _logger = logger;
        _layout = new PhyreLayout(logger);
    }

    public void Describe(nint mesh, string clusterPath, string shapeName)
    {
        if (!IsPlausible(mesh)) return;

        bool wasSuppressed = false;
        if (_assetByMesh.TryGetValue(mesh, out MeshAsset previous))
        {
            if (previous.Cluster == clusterPath) return;

            // Bot: A recycled address: everything learned about it belonged to a different object.
            wasSuppressed = _suppressedMeshes.Remove(mesh);
        }

        // Bot: Read now, while FFX is rendering the mesh: publishing can run after its cluster is released.
        _assetByMesh[mesh] = new MeshAsset(clusterPath, shapeName, ReadSegments(mesh));

        bool suppressed = MatchesSuppression(clusterPath, shapeName);
        if (suppressed) _suppressedMeshes.Add(mesh);
        if (suppressed || wasSuppressed) PublishSuppressedSegments();
    }

    public void SetSuppression(IReadOnlyList<(string Cluster, string Shape)> entries)
    {
        _suppressionEntries.Clear();
        _suppressionEntries.AddRange(entries);
        _suppressedMeshes.Clear();

        foreach ((nint mesh, MeshAsset asset) in _assetByMesh)
        {
            if (MatchesSuppression(asset.Cluster, asset.Shape)) _suppressedMeshes.Add(mesh);
        }

        PublishSuppressedSegments();
    }

    // Bot: D3D thread.
    public bool IsSuppressed(nint segment) => Volatile.Read(ref _suppressedSegments).Contains(segment);

    private void PublishSuppressedSegments()
    {
        FrozenSet<nint> segments = _suppressedMeshes.Count == 0
            ? FrozenSet<nint>.Empty
            : _suppressedMeshes.SelectMany(mesh => _assetByMesh[mesh].Segments).ToFrozenSet();

        Volatile.Write(ref _suppressedSegments, segments);
    }

    // Bot: Render-time name reads drop the leading character, so the truncated form matches too.
    // Entry paths are level-name keys ('map/bsil/bsil05') or character models ('chr/pc/c001'),
    // embedded as a path segment in cluster paths under every address scheme the game uses. An
    // empty entry shape matches every shape under its path.
    private bool MatchesSuppression(string clusterPath, string shapeName)
    {
        string path = TravelMapLanguages.RoomPathOf($"/{clusterPath}");
        foreach ((string level, string shape) in _suppressionEntries)
        {
            bool wholePath = shape.Length == 0;
            if (!wholePath && shape != shapeName && (shape.Length < 2 || shape[1..] != shapeName)) continue;

            if (path.Contains($"/{level}/", StringComparison.OrdinalIgnoreCase))
            {
                return true;
            }
        }

        return false;
    }

    /// <summary>Bot: Drops everything learned; called when FFX releases a cluster. Suppression
    /// entries survive - recycled mesh addresses re-match as they re-describe.</summary>
    public void Reset()
    {
        _assetByMesh.Clear();
        _suppressedMeshes.Clear();
        PublishSuppressedSegments();
    }

    private nint[] ReadSegments(nint mesh)
    {
        int segmentStride = _layout.MeshSegmentStride;
        if (segmentStride <= 0) return [];

        if (!PhyreLayout.TryReadArray(mesh + MeshSegmentsOffset, out nint segments, out uint segmentCount))
        {
            if (_unreadableMeshes++ < MaxReportsPerKind)
            {
                _logger.Warning($"[mesh-identity] mesh 0x{mesh:X8} has no readable segment array.");
            }
            return [];
        }

        nint[] addresses = new nint[segmentCount];
        for (uint s = 0; s < segmentCount; s++)
        {
            addresses[s] = segments + (nint)(s * (uint)segmentStride);
        }
        return addresses;
    }
}
