using System;
using System.Collections.Frozen;
using System.Collections.Generic;
using System.Linq;
using System.Threading;

using Fahrenheit;

using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: The asset a PMesh came from: the cluster path is the identity, the shape name is only what the
// mesh was exported as.
internal readonly record struct MeshAsset(string Cluster, string Shape)
{
    public override string ToString() => $"{Cluster[(Cluster.LastIndexOf('/') + 1)..]}#{Shape}";
}

// Bot: Resolves a bound vertex buffer to the PMesh segment whose data blocks name it. Identity, not
// correlation: nothing depends on what was rendering when. The segment is Phyre's material unit, so
// it is the identity draws carry. The game thread owns all of it; draws, on FFX's D3D thread, read only
// the published set of suppressed buffers, which is replaced whole and never changed.
internal sealed unsafe class MeshGeometryIdentity
{
    // Bot: How many segments of one mesh a claim can tell apart; the tail shares the last index.
    private const int MaxSegmentIndex = (1 << 6) - 1;

    // Bot: PMesh and PMeshSegmentD3D11 field offsets, from petypes.g.cs.
    private const int MeshSegmentsOffset      = 0x00;
    private const int SegmentVertexDataOffset = 0x28;
    private const int BlockBuffersOffset      = 0x18;

    private const int MaxReportsPerKind = 4;

    private readonly FhLogger _logger;
    private readonly PhyreLayout _layout;

    private readonly Dictionary<nint, MeshAsset> _assetByMesh = new();

    private readonly List<(string Cluster, string Shape)> _suppressionEntries = new();
    private readonly HashSet<nint> _suppressedMeshes = new();

    private readonly Dictionary<nint, HashSet<(nint Mesh, int Segment)>> _claimsByBuffer = new();

    private readonly HashSet<nint> _walkedMeshes = new();

    private FrozenSet<nint> _suppressedBuffers = FrozenSet<nint>.Empty;

    // Bot: Written once from the D3D thread, read by walks on the game thread.
    private nint _vertexBufferVftable;
    private long _vftableMismatches;
    private long _unreadableMeshes;
    private long _segmentIndexOverflows;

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
            _walkedMeshes.Remove(mesh);
            wasSuppressed = _suppressedMeshes.Remove(mesh);
        }

        _assetByMesh[mesh] = new MeshAsset(clusterPath, shapeName);

        bool suppressed = MatchesSuppression(clusterPath, shapeName);
        if (suppressed) _suppressedMeshes.Add(mesh);
        if (suppressed || wasSuppressed) PublishSuppressedBuffers();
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

        PublishSuppressedBuffers();
    }

    // Bot: D3D thread.
    public bool IsSuppressed(nint vertexBuffer) => Volatile.Read(ref _suppressedBuffers).Contains(vertexBuffer);

    private void PublishSuppressedBuffers()
    {
        FrozenSet<nint> buffers = _suppressedMeshes.Count == 0
            ? FrozenSet<nint>.Empty
            : _claimsByBuffer.Where(entry => entry.Value.Any(claim => _suppressedMeshes.Contains(claim.Mesh)))
                             .Select(entry => entry.Key)
                             .ToFrozenSet();

        Volatile.Write(ref _suppressedBuffers, buffers);
    }

    // Bot: Render-time name reads drop the leading character, so the truncated form matches too.
    // Entry paths are level-name keys ('map/bsil/bsil05') or character models ('chr/pc/c001'),
    // embedded as a path segment in cluster paths under every address scheme the game uses. An
    // empty entry shape matches every shape under its path.
    private bool MatchesSuppression(string clusterPath, string shapeName)
    {
        foreach ((string level, string shape) in _suppressionEntries)
        {
            bool wholePath = shape.Length == 0;
            if (!wholePath && shape != shapeName && (shape.Length < 2 || shape[1..] != shapeName)) continue;

            if (($"/{clusterPath}").Contains($"/{level}/", StringComparison.OrdinalIgnoreCase))
            {
                return true;
            }
        }

        return false;
    }

    public void Observe(nint mesh)
    {
        if (!IsPlausible(mesh) || !_walkedMeshes.Add(mesh)) return;

        Walk(mesh);
        if (_suppressedMeshes.Contains(mesh)) PublishSuppressedBuffers();
    }

    /// <summary>Bot: Drops everything learned; called when FFX releases a cluster. Suppression
    /// entries survive - recycled mesh addresses re-match as they re-describe.</summary>
    public void Reset()
    {
        _assetByMesh.Clear();
        _claimsByBuffer.Clear();
        _walkedMeshes.Clear();
        _suppressedMeshes.Clear();
        PublishSuppressedBuffers();
    }

    /// <summary>Bot: Teaches the type check what an ID3D11Buffer looks like in this process. D3D thread.</summary>
    public void NoteBoundVertexBuffer(nint buffer)
    {
        if (Volatile.Read(ref _vertexBufferVftable) != 0 || !IsPlausible(buffer)) return;

        Volatile.Write(ref _vertexBufferVftable, *(nint*)buffer);
    }

    // Bot: PMesh -> segments -> vertex data blocks -> the D3D buffer each block sits in.
    private void Walk(nint mesh)
    {
        int segmentStride = _layout.MeshSegmentStride;
        int blockStride   = _layout.DataBlockStride;
        if (segmentStride <= 0 || blockStride <= 0) return;

        if (!PhyreLayout.TryReadArray(mesh + MeshSegmentsOffset, out nint segments, out uint segmentCount))
        {
            if (_unreadableMeshes++ < MaxReportsPerKind)
            {
                _logger.Warning($"[mesh-identity] mesh 0x{mesh:X8} has no readable segment array.");
            }
            return;
        }

        if (segmentCount > MaxSegmentIndex + 1 && _segmentIndexOverflows++ < MaxReportsPerKind)
        {
            _logger.Warning(
                $"[mesh-identity] mesh 0x{mesh:X8} has {segmentCount} segments; ids only carry " +
                $"{MaxSegmentIndex + 1}, so the tail shares segment {MaxSegmentIndex}.");
        }

        for (uint s = 0; s < segmentCount; s++)
        {
            nint segment = segments + (nint)(s * (uint)segmentStride);

            if (!PhyreLayout.TryReadArray(segment + SegmentVertexDataOffset, out nint blocks, out uint blockCount))
            {
                continue;
            }

            int segmentIndex = (int)uint.Min(s, MaxSegmentIndex);
            for (uint b = 0; b < blockCount; b++)
            {
                MapBlockBuffers(blocks + (nint)(b * (uint)blockStride), mesh, segmentIndex);
            }
        }
    }

    // Bot: The PSharray element pointer is the ID3D11Buffer itself - measured, no wrapper struct.
    private void MapBlockBuffers(nint block, nint mesh, int segmentIndex)
    {
        if (!PhyreLayout.TryReadArray(block + BlockBuffersOffset, out nint buffer, out uint bufferCount)) return;

        int bufferStride = _layout.DataBlockBufferStride;
        if (bufferStride <= 0) return;

        for (uint i = 0; i < bufferCount; i++)
        {
            nint candidate = buffer + (nint)(i * (uint)bufferStride);
            if (IsVertexBuffer(candidate)) Map(candidate, mesh, segmentIndex);
        }
    }

    // Bot: Type check by vtable, learned from a buffer the game actually bound.
    private bool IsVertexBuffer(nint candidate)
    {
        if (!IsPlausible(candidate)) return false;

        nint vftable = Volatile.Read(ref _vertexBufferVftable);
        if (vftable == 0) return true;

        if (*(nint*)candidate == vftable) return true;

        if (_vftableMismatches++ < MaxReportsPerKind)
        {
            _logger.Warning(
                $"[mesh-identity] 0x{candidate:X8} has vftable 0x{*(nint*)candidate:X8}, " +
                $"expected 0x{vftable:X8}; not mapped.");
        }
        return false;
    }

    private void Map(nint buffer, nint mesh, int segmentIndex)
    {
        if (!_claimsByBuffer.TryGetValue(buffer, out HashSet<(nint Mesh, int Segment)>? claims))
        {
            _claimsByBuffer[buffer] = claims = new HashSet<(nint Mesh, int Segment)>();
        }

        claims.Add((mesh, segmentIndex));
    }

}
