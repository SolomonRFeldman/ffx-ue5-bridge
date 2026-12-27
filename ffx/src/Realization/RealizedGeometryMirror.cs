using System.Collections.Frozen;
using System.Collections.Generic;
using System.Linq;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: One segment of a realized model, numbered as its 'FXSK' payload lists them.
internal readonly record struct RealizedSegment(ushort ModelId, ushort Mesh, ushort Segment);

// Bot: A model's geometry on its way back from the GPU, with the cluster objects and buffer slots it was asked of.
internal sealed record PendingReadback(ushort ModelId, int ActorSlot, IReadOnlyList<nint> ClusterObjects, int SlotCount);

// Bot: The store ffx.realized-geometry: the 'FXSK' with geometry of each model UE5 realizes, keyed by its id in hex. FFX
// keeps geometry only on the GPU, so it is read back once per model while an actor of it is enabled; withdrawn when UE5 stops realizing the
// model or Fahrenheit's cluster map no longer lists the objects it was read from. Game thread, except OnDraw and
// SegmentsByAddress.
internal sealed class RealizedGeometryMirror
{
    private readonly FhLogger                   _logger;
    private readonly StoreSender<ModelFile>    _store = Ue5Channels.SendStore<ModelFile>("ffx.realized-geometry");
    private readonly CharacterSkeletonExtractor _extractor;
    private readonly GpuBufferReadback          _readback = new();

    private readonly HashSet<ushort> _settled = new();
    private readonly Dictionary<ushort, (nint Address, RealizedSegment Segment)[]> _segmentsByModel = new();
    private readonly Dictionary<ushort, IReadOnlyList<nint>> _clusterObjectsByModel = new();
    private readonly List<ushort> _stale = new();

    private FrozenDictionary<nint, RealizedSegment> _segmentsByAddress = FrozenDictionary<nint, RealizedSegment>.Empty;

    private PendingReadback? _awaitingReadback;

    public RealizedGeometryMirror(FhLogger logger)
    {
        _logger    = logger;
        _extractor = new CharacterSkeletonExtractor(logger);
    }

    // Bot: Draw thread. Every segment of every published model, by the PMeshSegment address its draws carry.
    public FrozenDictionary<nint, RealizedSegment> SegmentsByAddress => Volatile.Read(ref _segmentsByAddress);

    public bool IsPublished(ushort modelId) => _segmentsByModel.ContainsKey(modelId);

    public void OnPlatformBound(nint device) => _readback.OnPlatformBound(device);

    public void OnDraw(nint deviceContext) => _readback.OnDraw(deviceContext);

    // Bot: Adds to changed every model published or withdrawn by this call.
    public void Sync(IReadOnlySet<ushort> requested, ICollection<ushort> changed)
    {
        WithdrawStale(requested, changed);

        if (_awaitingReadback is { } awaiting) FinishReadback(awaiting, requested, changed);
        else                                   StartNextReadback(requested);
    }

    private void StartNextReadback(IReadOnlySet<ushort> requested)
    {
        if (requested.Count == 0) return;

        for (int slot = 0; slot < ActorArray.Count; slot++)
        {
            if (!ActorArray.TryReadEnabledModel(slot, out ushort modelId)) continue;
            if (!requested.Contains(modelId) || _settled.Contains(modelId)) continue;

            if (!ModelPath.ToPath(modelId, out string cluster))
            {
                _logger.Error($"[realized] model 0x{modelId:X4} has no known cluster kind; not realized.");
                _settled.Add(modelId);
                continue;
            }

            IReadOnlyList<nint> clusterObjects = ClusterObjectsOf(modelId);
            List<nint> bufferSlots = _extractor.ResidentBufferSlots(ModelPath.AssetSuffix(cluster));
            if (bufferSlots.Count == 0) continue;

            _readback.Request(bufferSlots);
            _awaitingReadback = new PendingReadback(modelId, slot, clusterObjects, bufferSlots.Count);
            return;
        }
    }

    private void FinishReadback(PendingReadback pending, IReadOnlySet<ushort> requested, ICollection<ushort> changed)
    {
        ushort modelId = pending.ModelId;
        if (!requested.Contains(modelId))
        {
            _readback.Cancel();
            _awaitingReadback = null;
            return;
        }

        if (!_readback.TryTake(out Dictionary<nint, byte[]> buffers)) return;
        _awaitingReadback = null;

        // Bot: The actor may have changed model, or FFX reloaded the cluster, while the readback was in flight; the next
        // update starts over.
        if (!ActorArray.TryReadEnabledModel(pending.ActorSlot, out ushort current) || current != modelId) return;
        if (!ClusterObjectsOf(modelId).SequenceEqual(pending.ClusterObjects)) return;

        ModelPath.ToPath(modelId, out string cluster);
        if (buffers.Count != pending.SlotCount)
        {
            _logger.Error($"[realized] {cluster}: {pending.SlotCount - buffers.Count} of its {pending.SlotCount} GPU buffers came back empty; not realized.");
            _settled.Add(modelId);
            return;
        }

        CharacterExtractResult result = _extractor.ExtractResident(ModelPath.AssetSuffix(cluster), slot => buffers.GetValueOrDefault(slot),
                                                                   out List<ExtractedMesh> meshes);
        if (result == CharacterExtractResult.NotReady) return;

        _settled.Add(modelId);
        if (result != CharacterExtractResult.Success)
        {
            _logger.Error($"[realized] {cluster}: no mesh in its resident cluster ({result}); not realized.");
            return;
        }

        ChrData? chr = ChrDataReader.ReadLive(ActorArray.Address(pending.ActorSlot));
        if (chr == null)
        {
            _logger.Error($"[realized] {cluster}: no skeleton in its model data; not realized.");
            return;
        }

        ChrCloth? cloth = ChrClothReader.ReadLive(ActorArray.Address(pending.ActorSlot), modelId, meshes, out string? clothError);
        if (cloth == null) _logger.Error($"[realized] {cluster}: its cloth can't be read ({clothError}); it stays rigid.");

        _store.Set(RealizedStoreKeys.Of(modelId), new ModelFile(CharacterSkeletonWriter.ToBytes(cluster, modelId, chr, meshes, cloth)));
        _clusterObjectsByModel[modelId] = pending.ClusterObjects;
        IndexSegments(modelId, meshes);
        changed.Add(modelId);
    }

    private void IndexSegments(ushort modelId, List<ExtractedMesh> meshes)
    {
        List<(nint Address, RealizedSegment Segment)> segments = new();
        for (int mesh = 0; mesh < meshes.Count; mesh++)
        {
            for (int segment = 0; segment < meshes[mesh].Segments.Count; segment++)
            {
                segments.Add((meshes[mesh].Segments[segment].Address, new RealizedSegment(modelId, (ushort)mesh, (ushort)segment)));
            }
        }

        _segmentsByModel[modelId] = segments.ToArray();
        PublishSegmentAddresses();
    }

    private void WithdrawStale(IReadOnlySet<ushort> requested, ICollection<ushort> changed)
    {
        _stale.Clear();
        foreach (ushort modelId in _settled)
        {
            if (!requested.Contains(modelId) || (IsPublished(modelId) && !IsStillResident(modelId))) _stale.Add(modelId);
        }
        if (_stale.Count == 0) return;

        bool withdrewSegments = false;
        foreach (ushort modelId in _stale)
        {
            _settled.Remove(modelId);
            _clusterObjectsByModel.Remove(modelId);
            if (!_segmentsByModel.Remove(modelId)) continue;

            _store.Remove(RealizedStoreKeys.Of(modelId));
            changed.Add(modelId);
            withdrewSegments = true;
        }

        if (withdrewSegments) PublishSegmentAddresses();
    }

    // Bot: A cluster released and loaded again holds new segments, so the indexed addresses would name freed memory.
    private bool IsStillResident(ushort modelId)
    {
        IReadOnlyList<nint> current = ClusterObjectsOf(modelId);
        return current.Count > 0 && current.SequenceEqual(_clusterObjectsByModel[modelId]);
    }

    private static IReadOnlyList<nint> ClusterObjectsOf(ushort modelId) =>
        ModelPath.ToPath(modelId, out string cluster) ? ClusterSourceMap.Shared.ObjectsOf(ModelPath.AssetSuffix(cluster)) : [];

    private void PublishSegmentAddresses()
    {
        Dictionary<nint, RealizedSegment> byAddress = new();
        foreach ((nint Address, RealizedSegment Segment)[] segments in _segmentsByModel.Values)
        {
            foreach ((nint address, RealizedSegment segment) in segments) byAddress[address] = segment;
        }

        Volatile.Write(ref _segmentsByAddress, byAddress.ToFrozenDictionary());
    }
}
