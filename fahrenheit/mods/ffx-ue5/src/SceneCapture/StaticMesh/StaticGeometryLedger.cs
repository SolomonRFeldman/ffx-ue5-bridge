using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: Owns the write-once static vertex region: which draws have settled into it, where the next
// draw appends, and the run captured this frame that still needs packing.
internal sealed class StaticGeometryLedger
{
    private const uint RegionStart =
        SceneGeometrySharedBuffer.StaticVertexBase * CanonicalVertex.StrideBytes;

    private const uint RegionEnd =
        (SceneGeometrySharedBuffer.StaticVertexBase + SceneGeometrySharedBuffer.MaxStaticVertices)
        * CanonicalVertex.StrideBytes;

    private readonly FhLogger _logger;

    private readonly Dictionary<(nint VertexBuffer, uint Start, uint Count, int BaseVertex), SceneDrawRecord>
        _settled = new();

    private uint _appendOffset = RegionStart;
    private bool _fullReported;
    private uint _packFirstVertex;

    public StaticGeometryLedger(FhLogger logger) => _logger = logger;

    public uint PackFirstVertex => _packFirstVertex;
    public uint PackVertexCount { get; private set; }

    public bool TryGetSettled(
        (nint VertexBuffer, uint Start, uint Count, int BaseVertex) key, out SceneDrawRecord record)
        => _settled.TryGetValue(key, out record!);

    // Bot: A full region reports once and refuses; the caller falls back to per-frame capture and
    // drops the wire flag with it so UE5 does not freeze per-frame data.
    public bool TryReserve(uint requiredBytes, out uint appendAt)
    {
        appendAt = _appendOffset;
        if (_appendOffset + requiredBytes <= RegionEnd) return true;

        if (!_fullReported)
        {
            _fullReported = true;
            _logger.Warning("[scene-capture] static vertex region full; overflow captured per frame.");
        }
        return false;
    }

    public void Commit(
        (nint VertexBuffer, uint Start, uint Count, int BaseVertex) key,
        SceneDrawRecord record, uint requiredBytes)
    {
        _settled[key] = record;

        if (PackVertexCount == 0) _packFirstVertex = record.ByteOffset / CanonicalVertex.StrideBytes;
        PackVertexCount += record.VertexCount;

        _appendOffset += requiredBytes;
    }

    public void BeginFrame() => PackVertexCount = 0;

    public void Reset()
    {
        _settled.Clear();
        _appendOffset = RegionStart;
        _fullReported = false;
        PackVertexCount = 0;
    }
}
