using System;
using System.Diagnostics;
using System.Numerics;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Proof-of-concept probe. Snapshots every actor's placement at the end of FFX's game update and compares it
// with the placement read at Present, to show whether publishing placements at PostUpdate would change them.
internal sealed class PlacementTimingProbe
{
    private sealed record Snapshot(long Sequence, nint ArrayBase, ActorPlacement[] Placements);

    private const double ReportSeconds = 10.0;

    private readonly FhLogger _logger;
    private readonly Stopwatch _sinceReport = Stopwatch.StartNew();

    private Snapshot? _latest;
    private Snapshot? _previousCompared;
    private int _framesMovedSinceLast;
    private long _postUpdates;
    private long _preUpdates;
    private long _lastComparedSequence;

    private int _presents, _compared, _framesDiffering, _slotsDiffering, _presentsMidUpdate, _presentsWithoutNewUpdate;
    private int _presentsAfterSeveralUpdates, _drawnFlagDiffering;
    private float _maxTranslationDelta;

    public PlacementTimingProbe(FhLogger logger) => _logger = logger;

    public void OnPreUpdate() => Interlocked.Increment(ref _preUpdates);

    public void OnPostUpdate()
    {
        (nint arrayBase, int count) = ActorArray.Shape;
        var placements = new ActorPlacement[count];
        for (int slot = 0; slot < count; slot++) placements[slot] = ActorPlacementReader.Read(slot);

        long sequence = Interlocked.Increment(ref _postUpdates);
        Volatile.Write(ref _latest, new Snapshot(sequence, arrayBase, placements));
    }

    public void OnPresent()
    {
        _presents++;
        Snapshot? snapshot = Volatile.Read(ref _latest);
        if (Interlocked.Read(ref _preUpdates) > Interlocked.Read(ref _postUpdates)) _presentsMidUpdate++;

        if (snapshot is null || snapshot.ArrayBase != ActorArray.Shape.Base || snapshot.Placements.Length != ActorArray.Count)
        {
            Report();
            return;
        }

        if (snapshot.Sequence == _lastComparedSequence) _presentsWithoutNewUpdate++;
        if (snapshot.Sequence > _lastComparedSequence + 1 && _lastComparedSequence != 0) _presentsAfterSeveralUpdates++;
        _lastComparedSequence = snapshot.Sequence;

        _compared++;
        int differing = 0;
        for (int slot = 0; slot < snapshot.Placements.Length; slot++)
        {
            ActorPlacement atPresent = ActorPlacementReader.Read(slot);
            ActorPlacement atUpdate = snapshot.Placements[slot];
            if ((atPresent.Flags & ActorPlacementFlags.Drawn) == 0 && (atUpdate.Flags & ActorPlacementFlags.Drawn) == 0) continue;

            if (atPresent.Flags != atUpdate.Flags) _drawnFlagDiffering++;
            if (atPresent.RenderMatrix == atUpdate.RenderMatrix && atPresent.Flags == atUpdate.Flags) continue;

            differing++;
            float delta = Vector3.Distance(atPresent.RenderMatrix.Translation, atUpdate.RenderMatrix.Translation);
            _maxTranslationDelta = MathF.Max(_maxTranslationDelta, delta);
        }

        if (_previousCompared is { } previous && previous.Placements.Length == snapshot.Placements.Length && previous.Sequence != snapshot.Sequence)
        {
            for (int slot = 0; slot < snapshot.Placements.Length; slot++)
            {
                if (snapshot.Placements[slot].RenderMatrix == previous.Placements[slot].RenderMatrix) continue;
                _framesMovedSinceLast++;
                break;
            }
        }
        _previousCompared = snapshot;

        if (differing > 0) _framesDiffering++;
        _slotsDiffering += differing;
        Report();
    }

    private void Report()
    {
        if (_sinceReport.Elapsed.TotalSeconds < ReportSeconds) return;
        _sinceReport.Restart();

        _logger.Info($"[placement-timing] clock={FrameGateChannel.ClockEnabled} presents={_presents} compared={_compared} moved={_framesMovedSinceLast} " +
                     $"framesDiffering={_framesDiffering} slotsDiffering={_slotsDiffering} drawnFlagDiffering={_drawnFlagDiffering} " +
                     $"maxTranslationDelta={_maxTranslationDelta:F2} presentsMidUpdate={_presentsMidUpdate} " +
                     $"presentsWithoutNewUpdate={_presentsWithoutNewUpdate} presentsAfterSeveralUpdates={_presentsAfterSeveralUpdates}");

        _presents = _compared = _framesDiffering = _slotsDiffering = _presentsMidUpdate = 0;
        _presentsWithoutNewUpdate = _presentsAfterSeveralUpdates = _drawnFlagDiffering = 0;
        _maxTranslationDelta = 0;
        _framesMovedSinceLast = 0;
    }
}
