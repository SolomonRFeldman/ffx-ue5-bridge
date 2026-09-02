using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;

using Fahrenheit;

namespace FfxUe5;

// Bot: Dumps every model-owned motion bank in the game straight from disk, a time budget per game
// update, into a staging folder that replaces extract/motion when done; so the folder only ever
// holds a complete dump. Layout per clip: {bank key}/c{index}.fxmc, plus motion_names.tsv.
internal sealed class MotionBankDump
{
    private const string StagingSuffix   = ".partial";
    private const string MotionNamesFile = "motion_names.tsv";

    private readonly FhLogger _logger;
    private readonly string   _motionDirectory;
    private readonly string   _stagingDirectory;

    private readonly Queue<(ushort ModelId, int Group)> _pending = new();

    public MotionBankDump(FhLogger logger, string motionDirectory)
    {
        _logger           = logger;
        _motionDirectory  = motionDirectory;
        _stagingDirectory = motionDirectory + StagingSuffix;
    }

    public bool IsRunning { get; private set; }
    public int  Total     { get; private set; }
    public int  Done      => Total - _pending.Count;
    public int  Banks     { get; private set; }
    public int  Clips     { get; private set; }
    public int  Missing   { get; private set; }
    public int  Errors    { get; private set; }

    // Bot: False while FFX has not loaded its model tables yet.
    public bool Start()
    {
        _pending.Clear();
        for (int kind = 0; kind < ModelFileTable.KindCount; kind++)
        {
            foreach (ushort modelId in ModelFileTable.ModelIds(kind))
            {
                for (int group = 0; group < ModelFileTable.GroupCount; group++) _pending.Enqueue((modelId, group));
            }
        }

        if (_pending.Count == 0) return false;

        if (Directory.Exists(_stagingDirectory)) Directory.Delete(_stagingDirectory, recursive: true);
        Directory.CreateDirectory(_stagingDirectory);
        CharacterMotionNames.WriteTable(Path.Join(_stagingDirectory, MotionNamesFile));

        Total     = _pending.Count;
        Banks     = Clips = Missing = Errors = 0;
        IsRunning = true;
        _logger.Info($"[motion-dump] started: {Total} bank files across {ModelFileTable.KindCount} model kinds");
        return true;
    }

    // Bot: True once every file is done and the dump is in place.
    public bool Step(double budgetMilliseconds)
    {
        Stopwatch clock = Stopwatch.StartNew();
        while (_pending.Count > 0 && clock.Elapsed.TotalMilliseconds < budgetMilliseconds)
        {
            (ushort modelId, int group) = _pending.Dequeue();
            DumpFile(modelId, group);
        }

        if (_pending.Count > 0) return false;

        if (Directory.Exists(_motionDirectory)) Directory.Delete(_motionDirectory, recursive: true);
        Directory.Move(_stagingDirectory, _motionDirectory);

        IsRunning = false;
        _logger.Info($"[motion-dump] done: {Banks} banks, {Clips} clips, {Missing} bank files absent, {Errors} errors, into {_motionDirectory}");
        return true;
    }

    public void Abandon()
    {
        _pending.Clear();
        IsRunning = false;
        if (Directory.Exists(_stagingDirectory)) Directory.Delete(_stagingDirectory, recursive: true);
    }

    private void DumpFile(ushort modelId, int group)
    {
        (int module, int index) = ModelFileTable.MotionFileOf(modelId, group);

        using MotionFile? file = MotionFile.Read(module, index);
        if (file == null)
        {
            Missing++;
            return;
        }

        foreach (MotionBank bank in file.Banks) DumpBank(bank, group);
    }

    // Bot: Clips are named after the first motion that plays them, as the clip start names them live.
    private void DumpBank(MotionBank bank, int group)
    {
        string key = new MotionBankIdentity(MotionBankKind.ModelOwned, (short)group, bank.ModelId, 0).KeyFor(bank.ModelId);

        foreach (string error in bank.Errors)
        {
            Errors++;
            _logger.Error($"[motion-dump] {key}: {error}");
        }

        Dictionary<int, int> firstMotionByClip = new();
        foreach (MotionSequence sequence in MotionBankReader.ReadSequences(bank.Mseq))
        {
            foreach (MotionSequenceOp op in MotionSequenceScript.Decode(sequence.Script)
                         .Where(op => op.Code == MotionSequenceOpCode.Play))
            {
                firstMotionByClip.TryAdd(op.Operands[0], CharacterMotionNames.GlobalId(bank.ModelId, sequence.MotionId));
            }
        }

        string bankDirectory = Path.Join(_stagingDirectory, key);
        foreach (MotionClip clip in bank.Clips)
        {
            MotionClipWriter.Write(Path.Join(bankDirectory, $"c{clip.Index}.fxmc"), bank.ModelId,
                                   firstMotionByClip.GetValueOrDefault(clip.Index, -1), clip);
            Clips++;
        }

        Banks++;
    }
}
