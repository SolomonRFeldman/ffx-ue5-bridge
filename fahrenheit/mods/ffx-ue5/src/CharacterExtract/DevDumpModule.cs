using System;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Serves the UE5 editor's "dump the whole game" request: every model's motion banks (a time budget
// per update), then every model's skeleton and geometry (one cluster load per update). Idle cost is one
// MMF poll per update.
[FhLoad(FhGameId.FFX)]
public sealed class DevDumpModule : FhModule
{
    private const double BudgetMilliseconds = 12.0;

    private readonly DevDumpChannel      _channel = new();
    private readonly VertexBufferCapture _capture;
    private readonly GpuBufferReadback   _readback;

    private MotionBankDump?    _motionDump;
    private ModelSkeletonDump? _skeletonDump;

    public DevDumpModule()
    {
        _capture  = new VertexBufferCapture(_logger);
        _readback = new GpuBufferReadback();
    }

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        string extract = Path.Join(mod_context.Paths.ModDir.FullName, "extract");
        _motionDump   = new MotionBankDump(_logger, Path.Join(extract, "motion"));
        _skeletonDump = new ModelSkeletonDump(_logger, _capture, _readback, Path.Join(extract, "skeletons"));
        _channel.Open(_logger);

        FhApi.Events.Common.Rendering.PlatformBound.subscribe(on_platform_bound);
        FhApi.Events.Common.Rendering.DrawIndexed.subscribe(on_draw_indexed);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_platform_bound(PlatformBoundEventArgs e)
    {
        _capture.OnPlatformBound(this, e.Device);
        _readback.OnPlatformBound(e.Device);
    }

    // Bot: An exception must not leave a draw callback: it would unwind into FFX and end the process.
    private void on_draw_indexed(UiDrawIndexedEventArgs e)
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
            if (!_motionDump!.IsRunning && !_skeletonDump!.IsRunning && !TryStart()) return;

            bool finished = _motionDump.IsRunning ? _motionDump.Step(BudgetMilliseconds) && !_skeletonDump!.IsRunning
                                                  : _skeletonDump!.Step();
            _channel.Progress(_motionDump, _skeletonDump!);

            if (!finished) return;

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
}
