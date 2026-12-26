using System;
using System.Diagnostics;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Serves the UE5 editor's "dump the whole game" request: every motion bank on disk (a time budget per
// update), then every model's skeleton and geometry (one cluster load per update), then the battle effect, field
// effect and spell catalogs. It costs nothing while idle.
[FhLoad(FhGameId.FFX)]
public sealed class DevDumpModule : FhModule
{
    private const double BudgetMilliseconds = 12.0;

    private readonly StateChannel<DumpProgress> _progress = Ue5Channels.State<DumpProgress>("ffx.dump");
    private readonly VertexBufferCapture _capture = VertexBufferCapture.Shared;
    private readonly GpuBufferReadback   _readback;

    private MotionBankDump?    _motionDump;
    private ModelSkeletonDump? _skeletonDump;
    private string             _effectCatalogPath = "";
    private string             _fieldEffectCatalogPath = "";
    private string             _spellCatalogPath = "";

    private uint? _asked;
    private uint  _request;

    public DevDumpModule()
    {
        _readback = new GpuBufferReadback();
    }

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        string extract = Path.Join(mod_context.Paths.ModDir.FullName, "extract");
        _motionDump   = new MotionBankDump(_logger, Path.Join(extract, "motion"));
        _skeletonDump = new ModelSkeletonDump(_logger, _capture, _readback, Path.Join(extract, "skeletons"));
        _effectCatalogPath = Path.Join(extract, "effects", "battle_effects.json");
        _fieldEffectCatalogPath = Path.Join(extract, "effects", "field_effects.json");
        _spellCatalogPath = Path.Join(extract, "effects", "spells.json");
        Ue5Channels.Receive<DumpRequest>("ffx.dump", asked => _asked = asked.Request);

        RenderingEvents.PlatformBound.Subscribe(on_platform_bound);
        RenderingEvents.DrawIndexed.Subscribe(on_draw_indexed);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_platform_bound(PlatformBoundEventArgs e)
    {
        _capture.OnPlatformBound(this, _logger, e.Device);
        _readback.OnPlatformBound(e.Device);
    }

    // Bot: An exception must not leave a draw callback: it would unwind into FFX and end the process.
    private void on_draw_indexed(DrawIndexedEventArgs e)
    {
        try
        {
            _readback.OnDraw(e.DeviceContext);
        }
        catch (Exception ex)
        {
            _logger.Error($"[dev-dump] buffer readback threw: {ex}");
        }
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        try
        {
            if (!_motionDump!.IsRunning && !_skeletonDump!.IsRunning)
            {
                if (!TryStart()) return;
            }
            else
            {
                JoinRunningDump();
            }

            bool finished = _motionDump.IsRunning ? _motionDump.Step(BudgetMilliseconds) && !_skeletonDump!.IsRunning
                                                  : _skeletonDump!.Step();
            if (!finished)
            {
                Report(DumpStage.Running);
                return;
            }

            WriteEffectCatalog();
            WriteFieldEffectCatalog();
            WriteSpellCatalog();
            Report(DumpStage.Done);
        }
        catch (Exception ex)
        {
            _logger.Error($"[dev-dump] dump threw: {ex}");
            _motionDump!.Abandon();
            _skeletonDump!.Abandon();
            Report(DumpStage.Failed);
        }
    }

    private bool TryStart()
    {
        if (_asked is not uint request) return false;
        _asked   = null;
        _request = request;
        if (_motionDump!.Start() && _skeletonDump!.Start()) return true;

        _logger.Warning("[dev-dump] not ready: FFX has not loaded its model tables, or the vertex capture or GPU readback is not set up");
        _motionDump.Abandon();
        _skeletonDump!.Abandon();
        Report(DumpStage.NotReady);
        return false;
    }

    // Bot: One dump writes everything, so a request that comes while it runs gets its answer.
    private void JoinRunningDump()
    {
        if (_asked is not uint request) return;
        _asked   = null;
        _request = request;
    }

    private void Report(DumpStage stage) => _progress.Set(new DumpProgress(
        _request, stage, _motionDump!.Done + _skeletonDump!.Done, _motionDump.Total + _skeletonDump.Total, _motionDump.Clips, _motionDump.Errors, _skeletonDump.Written));

    private void WriteEffectCatalog()
    {
        var timer = Stopwatch.StartNew();
        BattleEffectCatalog catalog = BattleEffectCatalogReader.Read();
        BattleEffectCatalogWriter.Write(_effectCatalogPath, catalog);
        _logger.Info($"[dev-dump] battle effect catalog: {catalog.Models.Count} models, {catalog.BattleCommon.Count} battle common numbers, {catalog.Unresolved.Count} unresolved, in {timer.ElapsedMilliseconds} ms");
        foreach (string unresolved in catalog.Unresolved) _logger.Warning($"[dev-dump] battle effect catalog: {unresolved}");
    }

    private void WriteFieldEffectCatalog()
    {
        var timer = Stopwatch.StartNew();
        FieldEffectCatalog catalog = FieldEffectCatalogReader.Read(new FieldEffectKeyReader());
        FieldEffectCatalogWriter.Write(_fieldEffectCatalogPath, catalog);
        _logger.Info($"[dev-dump] field effect catalog: {catalog.Levels.Count} levels, {catalog.Definitions.Count} definitions, {catalog.Unresolved.Count} unresolved, in {timer.ElapsedMilliseconds} ms");
        foreach (string unresolved in catalog.Unresolved) _logger.Error($"[dev-dump] field effect catalog: {unresolved}");
    }

    private void WriteSpellCatalog()
    {
        var timer = Stopwatch.StartNew();
        SpellCatalog catalog = SpellCatalogReader.Read();
        SpellCatalogWriter.Write(_spellCatalogPath, catalog);
        _logger.Info($"[dev-dump] spell catalog: {catalog.Spells.Count} magic ids, {catalog.Unresolved.Count} unresolved, in {timer.ElapsedMilliseconds} ms");
        foreach (string unresolved in catalog.Unresolved) _logger.Warning($"[dev-dump] spell catalog: {unresolved}");
    }
}
