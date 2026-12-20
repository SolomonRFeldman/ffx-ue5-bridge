using System;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Publishes the clip and frame FFX shows on every actor each update, and its babble, plus a tick per game update, and
// mirrors the motion banks and skeletons those clips name for as long as FFX holds them.
[FhLoad(FhGameId.FFX)]
public sealed class ActorAnimationModule : FhModule
{
    private readonly ActorAnimationChannel _channel = new();

    private MotionBankMirror?    _banks;
    private ActorSkeletonMirror? _skeletons;

    private bool _failed;
    private bool _mirrorsFailed;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _banks     = new MotionBankMirror(_logger);
        _skeletons = new ActorSkeletonMirror(_logger);

        _channel.Open(_logger);
        _banks.Open();
        _skeletons.Open();
        if (!_channel.IsOpen || !_banks.IsOpen || !_skeletons.IsOpen) return false;

        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(on_pre_update);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return new MotionBankRegistrationHook(_logger).Install(this)
            && new ClipStartHook(_logger, on_clip_start).Install(this)
            && new ClipClockHooks(_logger, on_clip_frame).Install(this)
            && new BabbleStartHooks(_logger, on_babble_start).Install(this);
    }

    private void on_pre_update(UpdateLoopEventArgs e) => _channel.AdvanceTick();

    private void on_post_update(UpdateLoopEventArgs e)
    {
        SyncMirrors();
        _channel.FollowActorArray();
        PublishBabbles();
    }

    private void SyncMirrors()
    {
        if (_mirrorsFailed) return;

        try
        {
            _banks!.Sync();
            _skeletons!.Sync();
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] mirror sync threw; banks and skeletons no longer follow FFX: {ex}");
            _mirrorsFailed = true;
        }
    }

    private void PublishBabbles()
    {
        if (_failed) return;

        try
        {
            _channel.PublishBabbles();
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] talking publish failed; channel stopped: {ex.Message}");
            _failed = true;
        }
    }

    private void on_babble_start(BabbleStart start)
    {
        if (_failed) return;

        try
        {
            _channel.PublishBabbleStart(start);
            ActorArray.TryReadEnabledModel(start.Slot, out ushort modelId);
            ModelPath.ToPath(modelId, out string model);
            _logger.Info($"[babble] {model} babbles at {start.Site.Script}/{start.Site.Offset}");
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] babble publish failed; channel stopped: {ex.Message}");
            _failed = true;
        }
    }

    private void on_clip_start(ActorClipStart start)
    {
        if (_failed) return;

        SyncMirrors();

        try
        {
            _channel.QueueClipStart(start);
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] publish failed; channel stopped: {ex.Message}");
            _failed = true;
        }
    }

    private void on_clip_frame(ActorClipFrame frame)
    {
        if (_failed) return;

        try
        {
            _channel.PublishClipFrame(frame);
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] clip frame publish failed; channel stopped: {ex.Message}");
            _failed = true;
        }
    }
}
