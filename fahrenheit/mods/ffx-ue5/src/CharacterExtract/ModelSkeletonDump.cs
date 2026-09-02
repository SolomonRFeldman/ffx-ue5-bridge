using System.Collections.Generic;
using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Dumps every model's CHRDATA and meshes, one model per update, into a staging folder that replaces
// extract/skeletons when done. A cluster FFX already holds (loadPCluster refuses a second copy) has its
// geometry read back from the GPU instead, which holds the queue until FFX's next draw.
internal sealed class ModelSkeletonDump
{
    private const string StagingSuffix = ".partial";
    private const string AssetRoot     = "/ffx_data/gamedata/ps3data/";

    private readonly FhLogger                   _logger;
    private readonly CharacterSkeletonExtractor _extractor;
    private readonly ClusterLoader              _loader;
    private readonly VertexBufferCapture        _capture;
    private readonly GpuBufferReadback          _readback;
    private readonly string                     _outputDirectory;
    private readonly string                     _stagingDirectory;

    private readonly Queue<(ushort ModelId, string Cluster)> _pending = new();

    private (ushort ModelId, string Cluster, ChrData Chr)? _awaitingReadback;

    public ModelSkeletonDump(FhLogger logger, VertexBufferCapture capture, GpuBufferReadback readback, string outputDirectory)
    {
        _logger              = logger;
        _extractor           = new CharacterSkeletonExtractor(logger);
        _loader              = new ClusterLoader(logger);
        _capture             = capture;
        _readback            = readback;
        _outputDirectory     = outputDirectory;
        _stagingDirectory    = outputDirectory + StagingSuffix;
    }

    public bool IsRunning { get; private set; }
    public int  Total     { get; private set; }
    public int  Done      => Total - _pending.Count - (_awaitingReadback == null ? 0 : 1);
    public int  Written   { get; private set; }
    public int  ReadBack  { get; private set; }
    public int  Skipped   { get; private set; }

    // Bot: False while the capture or the readback is not ready, or FFX has not loaded its model tables.
    public bool Start()
    {
        _pending.Clear();
        if (!_capture.IsReady || !_readback.IsReady) return false;

        for (int kind = 0; kind < ModelFileTable.KindCount; kind++)
        {
            foreach (ushort modelId in ModelFileTable.ModelIds(kind))
            {
                if (ModelPath.ToPath(modelId, out string cluster)) _pending.Enqueue((modelId, cluster));
            }
        }

        if (_pending.Count == 0) return false;

        if (Directory.Exists(_stagingDirectory)) Directory.Delete(_stagingDirectory, recursive: true);
        Directory.CreateDirectory(_stagingDirectory);

        Total     = _pending.Count;
        Written   = ReadBack = Skipped = 0;
        IsRunning = true;
        _logger.Info($"[skeleton-dump] started: {Total} models");
        return true;
    }

    // Bot: True once every model is done and the dump is in place.
    public bool Step()
    {
        if (_awaitingReadback is { } awaiting) FinishResident(awaiting.ModelId, awaiting.Cluster, awaiting.Chr);
        else if (_pending.Count > 0)          DumpModel(_pending.Dequeue());

        if (_pending.Count > 0 || _awaitingReadback != null) return false;

        if (Directory.Exists(_outputDirectory)) Directory.Delete(_outputDirectory, recursive: true);
        Directory.Move(_stagingDirectory, _outputDirectory);

        IsRunning = false;
        _logger.Info($"[skeleton-dump] done: {Written} written ({ReadBack} read back from clusters FFX holds), {Skipped} with no mesh or no file, into {_outputDirectory}");
        return true;
    }

    public void Abandon()
    {
        _pending.Clear();
        _readback.Cancel();
        _awaitingReadback = null;
        IsRunning = false;
        if (Directory.Exists(_stagingDirectory)) Directory.Delete(_stagingDirectory, recursive: true);
    }

    public static string FileName(string cluster) => $"{cluster.Replace('/', '_')}.fxsk";

    private void DumpModel((ushort ModelId, string Cluster) model)
    {
        string cluster = model.Cluster;

        ChrData? chr = ChrDataReader.ReadFile(model.ModelId);
        if (chr == null)
        {
            Skipped++;
            return;
        }

        switch (_extractor.ExtractByLoading(AssetRoot + ModelPath.AssetSuffix(cluster), _loader, _capture, out List<ExtractedMesh> meshes))
        {
            case CharacterExtractResult.Success:
                Write(model.ModelId, cluster, chr, meshes);
                return;

            case CharacterExtractResult.NotLoaded:
                DumpResident(model.ModelId, cluster, chr);
                return;

            default:
                Skipped++;
                return;
        }
    }

    private void DumpResident(ushort modelId, string cluster, ChrData chr)
    {
        List<nint> slots = _extractor.ResidentBufferSlots(ModelPath.AssetSuffix(cluster));
        if (slots.Count == 0)
        {
            Skipped++;
            _logger.Info($"[skeleton-dump] {cluster}: no cluster file");
            return;
        }

        _readback.Request(slots);
        _awaitingReadback = (modelId, cluster, chr);
    }

    private void FinishResident(ushort modelId, string cluster, ChrData chr)
    {
        if (!_readback.TryTake(out Dictionary<nint, byte[]> results)) return;
        _awaitingReadback = null;

        if (_extractor.ExtractResident(ModelPath.AssetSuffix(cluster), slot => results.GetValueOrDefault(slot), out List<ExtractedMesh> meshes) != CharacterExtractResult.Success)
        {
            Skipped++;
            return;
        }

        Write(modelId, cluster, chr, meshes);
        ReadBack++;
    }

    private void Write(ushort modelId, string cluster, ChrData chr, List<ExtractedMesh> meshes)
    {
        CharacterSkeletonWriter.Write(Path.Join(_stagingDirectory, FileName(cluster)), cluster, modelId, chr, meshes);
        Written++;
    }
}
