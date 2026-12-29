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
    private readonly ActorAnimationPublisher _publisher = new();

    private MotionBankMirror?    _banks;
    private ActorSkeletonMirror? _skeletons;

    private bool _failed;
    private bool _mirrorsFailed;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _banks     = new MotionBankMirror(_logger);
        _skeletons = new ActorSkeletonMirror(_logger);

        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(on_pre_update);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        GameUpdate.Ended += Publish;
        return new ActorArrayHook(_logger).Install(this)
            && new MotionBankRegistrationHook(_logger).Install(this)
            && new ClipStartHook(_logger, on_clip_start).Install(this)
            && new ClipClockHooks(_logger, on_clip_frame).Install(this)
            && new BabbleStartHooks(_logger, on_babble_start).Install(this);
    }

    private void on_pre_update(UpdateLoopEventArgs e) => _publisher.AdvanceTick();

    private void on_post_update(UpdateLoopEventArgs e) => SyncMirrors();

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

    private void Publish()
    {
        if (_failed) return;

        try
        {
            _publisher.Publish();
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] publish failed; UE5 gets no more animation: {ex.Message}");
            _failed = true;
        }
    }

    private void on_babble_start(BabbleStart start)
    {
        if (_failed) return;

        try
        {
            _publisher.StartBabble(start);
            ActorArray.TryReadEnabledModel(start.Slot, out ushort modelId);
            ModelPath.ToPath(modelId, out string model);
            _logger.Info($"[babble] {model} babbles at {start.Site.Script}/{start.Site.Offset}");
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] babble failed; UE5 gets no more animation: {ex.Message}");
            _failed = true;
        }
    }

    private void on_clip_start(ActorClipStart start)
    {
        if (_failed) return;

        SyncMirrors();

        try
        {
            _publisher.QueueClipStart(start);
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] clip start failed; UE5 gets no more animation: {ex.Message}");
            _failed = true;
        }
    }

    private void on_clip_frame(ActorClipFrame frame)
    {
        if (_failed) return;

        try
        {
            _publisher.ShowClipFrame(frame);
        }
        catch (Exception ex)
        {
            _logger.Error($"[actor-animation] clip frame failed; UE5 gets no more animation: {ex.Message}");
            _failed = true;
        }
    }
}
