using System;
using System.Collections.Generic;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Serves UE5 editor requests to extract a level cluster's geometry to a payload file for
// transient import. Idle cost is a disarmed bool check per CreateBuffer.
[FhLoad(FhGameId.FFX)]
public sealed class LevelExtractModule : FhModule
{
    private readonly StateChannel<LevelExtractAnswer> _answer = Ue5Channels.State<LevelExtractAnswer>("ffx.level-extract");
    private readonly Queue<LevelExtractRequest> _requests = new();

    private ClusterGeometryExtractor? _extractor;
    private FieldEffectExtractor? _fieldEffects;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _extractor = new ClusterGeometryExtractor(_logger);
        _fieldEffects = new FieldEffectExtractor(_logger);
        Ue5Channels.Receive<LevelExtractRequest>("ffx.level-extract", _requests.Enqueue);

        RenderingEvents.PlatformBound.Subscribe(on_platform_bound);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_platform_bound(PlatformBoundEventArgs e) => _extractor!.OnPlatformBound(this, e.Device);

    private void on_post_update(UpdateLoopEventArgs e)
    {
        if (_requests.TryDequeue(out LevelExtractRequest request)) _answer.Set(new LevelExtractAnswer(request.Request, Extract(request)));
    }

    private LevelExtractOutcome Extract(LevelExtractRequest request)
    {
        try
        {
            switch (_extractor!.Extract(request.ClusterPath, out List<ExtractedObject> objects))
            {
                case LevelExtractResult.Success:
                    LevelPayloadWriter.Write(request.OutputPath, request.ClusterPath, objects, _fieldEffects!.Extract(request.ClusterPath));
                    return LevelExtractOutcome.Success;

                case LevelExtractResult.NoData:
                    return LevelExtractOutcome.NoData;

                default:
                    return LevelExtractOutcome.NotReady;
            }
        }
        catch (Exception ex)
        {
            _logger.Error($"[level-extract] extraction threw: {ex}");
            return LevelExtractOutcome.Error;
        }
    }
}
