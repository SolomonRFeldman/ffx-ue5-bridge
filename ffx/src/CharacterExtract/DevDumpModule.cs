using System;
using System.Diagnostics;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Serves the UE5 editor's "dump the whole game" request: every motion bank on disk (a time budget per
// update), then every model's skeleton and geometry (one cluster load per update), then the battle effect, field
// effect and spell catalogs. Idle cost is one MMF poll per update.
[FhLoad(FhGameId.FFX)]
public sealed class DevDumpModule : FhModule
{
    private const double BudgetMilliseconds = 12.0;

    private readonly DevDumpChannel      _channel = new();
    private readonly VertexBufferCapture _capture = VertexBufferCapture.Shared;
    private readonly GpuBufferReadback   _readback;

    private MotionBankDump?    _motionDump;
    private ModelSkeletonDump? _skeletonDump;
    private string             _effectCatalogPath = "";
    private string             _fieldEffectCatalogPath = "";
    private string             _spellCatalogPath = "";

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
        _channel.Open(_logger);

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
            bool running = _motionDump!.IsRunning || _skeletonDump!.IsRunning;
            if (running) JoinRunningDump();
            else if (!TryStart()) return;

            bool finished = _motionDump.IsRunning ? _motionDump.Step(BudgetMilliseconds) && !_skeletonDump!.IsRunning
                                                  : _skeletonDump!.Step();
            _channel.Progress(_motionDump, _skeletonDump!);

            if (!finished) return;

            WriteEffectCatalog();
            WriteFieldEffectCatalog();
            WriteSpellCatalog();
            _channel.Respond(DevDumpChannel.ResponseCode.Success);
        }
        catch (Exception ex)
        {
            _logger.Error($"[dev-dump] dump threw: {ex}");
            _motionDump!.Abandon();
            _skeletonDump!.Abandon();
            _channel.Respond(DevDumpChannel.ResponseCode.Error);
        }
    }

    // Bot: A request made while a dump runs, as from an editor that was restarted, gets that dump's result.
    private void JoinRunningDump() => _channel.TryTakeRequest();

    private bool TryStart()
    {
        if (!_channel.TryTakeRequest()) return false;
        if (_motionDump!.Start() && _skeletonDump!.Start()) return true;

        _logger.Warning("[dev-dump] not ready: FFX has not loaded its model tables, or the vertex capture or GPU readback is not set up");
        _motionDump.Abandon();
        _skeletonDump!.Abandon();
        _channel.Respond(DevDumpChannel.ResponseCode.NotReady);
        return false;
    }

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
