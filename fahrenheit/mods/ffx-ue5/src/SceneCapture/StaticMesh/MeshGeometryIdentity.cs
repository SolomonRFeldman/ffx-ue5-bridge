using System;
using System.Collections.Generic;
using System.Linq;

using Fahrenheit;

using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: The asset a PMesh came from: the cluster path is the identity, the shape name is only what the
// mesh was exported as.
internal readonly record struct MeshAsset(string Cluster, string Shape)
{
    public override string ToString() => $"{Cluster[(Cluster.LastIndexOf('/') + 1)..]}#{Shape}";
}

// Bot: Unknown means identity has not resolved yet; the caller holds those draws rather than guessing.
internal enum GeometryVerdict { Unknown, Dynamic, Static }

// Bot: Resolves a bound vertex buffer to the PMesh segment whose data blocks name it, and rules on
// whether that geometry is static. Identity, not correlation: nothing depends on what was rendering
// when. The segment is Phyre's material unit, so it is the identity draws carry.
internal sealed unsafe class MeshGeometryIdentity
{
    // Bot: Segment ids pack (mesh id << 6) | segment index; 0 means unidentified.
    public const int SegmentIndexBits = 6;
    public const int MaxSegmentIndex  = (1 << SegmentIndexBits) - 1;

    // Bot: PMesh and PMeshSegmentD3D11 field offsets, from petypes.g.cs.
    private const int MeshSegmentsOffset      = 0x00;
    private const int SegmentVertexDataOffset = 0x28;
    private const int BlockBuffersOffset      = 0x18;

    private const int MaxReportsPerKind = 4;

    private readonly FhLogger _logger;
    private readonly PhyreLayout _layout;
    private readonly MeshDeformability _deformability;

    private readonly Dictionary<nint, MeshDeformation> _deformationByMesh = new();

    // Bot: Union of every instance class seen per mesh: one animated or cloned instance makes it non-static.
    private readonly Dictionary<nint, MeshInstanceClass> _classByMesh = new();

    private readonly Dictionary<nint, MeshAsset> _assetByMesh = new();

    private readonly List<(string Cluster, string Shape)> _suppressionEntries = new();
    private readonly HashSet<nint> _suppressedMeshes = new();

    private readonly Dictionary<nint, HashSet<(nint Mesh, int Segment)>> _claimsByBuffer = new();

    private readonly HashSet<nint> _walkedMeshes = new();

    // Bot: Per PMesh, not per buffer - a UE5 static mesh is the whole asset, one slot per segment.
    private readonly Dictionary<nint, int> _idByMesh = new();
    private int _nextMeshId = 1;   // 0 means unidentified

    private nint _vertexBufferVftable;
    private long _vftableMismatches;
    private long _unreadableMeshes;
    private long _segmentIndexOverflows;

    public MeshGeometryIdentity(FhLogger logger)
    {
        _logger        = logger;
        _layout        = new PhyreLayout(logger);
        _deformability = new MeshDeformability(_layout);
    }

    public void Describe(nint mesh, string clusterPath, string shapeName)
    {
        if (!IsPlausible(mesh)) return;

        if (_assetByMesh.TryGetValue(mesh, out MeshAsset previous))
        {
            if (previous.Cluster == clusterPath) return;

            // Bot: A recycled address: everything learned about it belonged to a different object.
            _walkedMeshes.Remove(mesh);
            _classByMesh.Remove(mesh);
            _deformationByMesh.Remove(mesh);
            _idByMesh.Remove(mesh);
        }

        _assetByMesh[mesh] = new MeshAsset(clusterPath, shapeName);

        if (MatchesSuppression(clusterPath, shapeName)) _suppressedMeshes.Add(mesh);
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
    }

    public bool IsSuppressed(nint vertexBuffer)
    {
        if (_suppressedMeshes.Count == 0) return false;
        if (!_claimsByBuffer.TryGetValue(vertexBuffer, out HashSet<(nint Mesh, int Segment)>? claims)) return false;

        foreach ((nint mesh, int _) in claims)
        {
            if (_suppressedMeshes.Contains(mesh)) return true;
        }

        return false;
    }

    // Bot: Render-time name reads drop the leading character, so the truncated form matches too.
    // Entry rooms are level-name keys ('map/bsil/bsil05'), embedded as a path segment in the
    // room's cluster paths under every address scheme the game uses.
    private bool MatchesSuppression(string clusterPath, string shapeName)
    {
        foreach ((string level, string shape) in _suppressionEntries)
        {
            if (shape != shapeName && (shape.Length < 2 || shape[1..] != shapeName)) continue;

            if (($"/{clusterPath}").Contains($"/{level}/", StringComparison.OrdinalIgnoreCase))
            {
                return true;
            }
        }

        return false;
    }

    public void Observe(nint mesh, MeshInstanceClass instance)
    {
        if (!IsPlausible(mesh) || !instance.IsKnown) return;

        if (_classByMesh.TryGetValue(mesh, out MeshInstanceClass existing))
        {
            _classByMesh[mesh] = existing.MergedWith(instance);
        }
        else
        {
            _classByMesh[mesh] = instance;
        }

        if (_walkedMeshes.Add(mesh)) Walk(mesh);
    }

    /// <summary>Bot: Drops everything learned; called when FFX releases a cluster. Suppression
    /// entries survive - recycled mesh addresses re-match as they re-describe.</summary>
    public void Reset()
    {
        _classByMesh.Clear();
        _assetByMesh.Clear();
        _deformationByMesh.Clear();
        _claimsByBuffer.Clear();
        _walkedMeshes.Clear();
        _idByMesh.Clear();
        _suppressedMeshes.Clear();
    }

    /// <summary>
    ///     Bot: A stable id per PMesh segment - (mesh id << 6) | segment index - zero until the
    ///     buffer resolves to exactly one segment.
    /// </summary>
    public int SegmentIdFor(nint vertexBuffer)
    {
        if (!_claimsByBuffer.TryGetValue(vertexBuffer, out HashSet<(nint Mesh, int Segment)>? claims)) return 0;
        if (claims.Count != 1) return 0;

        (nint mesh, int segment) = claims.First();

        if (!_idByMesh.TryGetValue(mesh, out int id))
        {
            _idByMesh[mesh] = id = _nextMeshId++;
        }

        return (id << SegmentIndexBits) | segment;
    }

    /// <summary>Bot: Teaches the type check what an ID3D11Buffer looks like in this process.</summary>
    public void NoteBoundVertexBuffer(nint buffer)
    {
        if (_vertexBufferVftable != 0 || !IsPlausible(buffer)) return;

        _vertexBufferVftable = *(nint*)buffer;
    }

    /// <summary>
    ///     Bot: Static: every mesh claiming this buffer cannot deform and has only static instances.
    ///     Dynamic: some claiming mesh deforms, animates or is an actor clone.
    /// </summary>
    public GeometryVerdict VerdictFor(nint vertexBuffer)
    {
        if (!_claimsByBuffer.TryGetValue(vertexBuffer, out HashSet<(nint Mesh, int Segment)>? claims) || claims.Count == 0)
        {
            return GeometryVerdict.Unknown;
        }

        foreach ((nint mesh, int _) in claims)
        {
            if (!_deformationByMesh.TryGetValue(mesh, out MeshDeformation deformation)
                || !_classByMesh.TryGetValue(mesh, out MeshInstanceClass instance))
            {
                return GeometryVerdict.Unknown;
            }

            if (deformation.CanDeform || !instance.IsStatic)
            {
                return GeometryVerdict.Dynamic;
            }
        }

        return GeometryVerdict.Static;
    }

    // Bot: PMesh -> segments -> vertex data blocks -> the D3D buffer each block sits in.
    private void Walk(nint mesh)
    {
        _deformationByMesh[mesh] = _deformability.Read(mesh);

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
        if (_vertexBufferVftable == 0) return true;

        if (*(nint*)candidate == _vertexBufferVftable) return true;

        if (_vftableMismatches++ < MaxReportsPerKind)
        {
            _logger.Warning(
                $"[mesh-identity] 0x{candidate:X8} has vftable 0x{*(nint*)candidate:X8}, " +
                $"expected 0x{_vertexBufferVftable:X8}; not mapped.");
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
