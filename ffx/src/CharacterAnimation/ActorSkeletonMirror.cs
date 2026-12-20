using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: Mirrors each model's geometry-free 'FXSK' skeleton into the skeleton store, keyed by its id in hex,
// from the first update an actor of it is enabled until Fahrenheit's cluster map stops listing its asset.
// Read by the plugin's FFXActorSkeletonMirror.h.
internal sealed class ActorSkeletonMirror
{
    public const string StoreName = "FFX_UE5_Skeletons";

    private const int ResidencyCheckInterval = 30;

    private readonly FhLogger                   _logger;
    private readonly MirrorStore                _store = new(StoreName);
    private readonly CharacterSkeletonExtractor _extractor;

    private readonly HashSet<ushort>            _mirrored = new();
    private readonly HashSet<ushort>            _settled = new();
    private readonly List<ushort>               _released = new();

    private int _updatesSinceResidencyCheck;

    public ActorSkeletonMirror(FhLogger logger)
    {
        _logger    = logger;
        _extractor = new CharacterSkeletonExtractor(logger);
    }

    public bool IsOpen => _store.IsOpen;

    public void Open() => _store.Open(_logger);

    public void Sync()
    {
        WithdrawReleased();

        for (int slot = 0; slot < ActorArray.Count; slot++)
        {
            if (!ActorArray.TryReadEnabledModel(slot, out ushort modelId) || _settled.Contains(modelId)) continue;

            Publish(slot, modelId);
        }

        _store.Commit();
    }

    private void WithdrawReleased()
    {
        if (++_updatesSinceResidencyCheck < ResidencyCheckInterval) return;
        _updatesSinceResidencyCheck = 0;

        _released.Clear();
        foreach (ushort modelId in _mirrored)
        {
            ModelPath.ToPath(modelId, out string cluster);
            if (ClusterSourceMap.Shared.ObjectsOf(ModelPath.AssetSuffix(cluster)).Count == 0) _released.Add(modelId);
        }

        foreach (ushort modelId in _released)
        {
            _mirrored.Remove(modelId);
            _settled.Remove(modelId);

            _store.Withdraw(KeyFor(modelId));
        }
    }

    private void Publish(int actorSlot, ushort modelId)
    {
        if (!ModelPath.ToPath(modelId, out string cluster))
        {
            _logger.Error($"[actor-skeleton] model 0x{modelId:X4} has no known cluster kind; no skeleton published.");
            _settled.Add(modelId);
            return;
        }

        // Bot: NotReady retries next update.
        CharacterExtractResult result = _extractor.ExtractResident(ModelPath.AssetSuffix(cluster), readBuffer: null, out List<ExtractedMesh> meshes);
        if (result is not (CharacterExtractResult.Success or CharacterExtractResult.NoData)) return;

        _settled.Add(modelId);

        // Bot: Some containers have no skeleton section (k201, k303, k403).
        ChrData? chr = ChrDataReader.ReadLive(ActorArray.Address(actorSlot));
        if (chr == null) return;

        _store.Publish(KeyFor(modelId), CharacterSkeletonWriter.ToBytes(cluster, modelId, chr, meshes));
        _mirrored.Add(modelId);
    }

    private static string KeyFor(ushort modelId) => $"{modelId:X4}";
}
