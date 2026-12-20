using System;
using System.Collections.Generic;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Serves UE5 editor requests to extract a level cluster's geometry to a payload file for
// transient import. Idle cost is one MMF poll per tick and a disarmed bool check per CreateBuffer.
[FhLoad(FhGameId.FFX)]
public sealed class LevelExtractModule : FhModule
{
    private readonly LevelExtractChannel _channel = new();

    private ClusterGeometryExtractor? _extractor;
    private FieldEffectExtractor? _fieldEffects;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _extractor = new ClusterGeometryExtractor(_logger);
        _fieldEffects = new FieldEffectExtractor(_logger);
        _channel.Open(_logger);

        RenderingEvents.PlatformBound.Subscribe(on_platform_bound);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_platform_bound(PlatformBoundEventArgs e) => _extractor!.OnPlatformBound(this, e.Device);

    private void on_post_update(UpdateLoopEventArgs e)
    {
        if (!_channel.TryReadRequest(out string clusterPath, out string outputPath)) return;

        LevelExtractChannel.ResponseCode code;
        try
        {
            code = Extract(clusterPath, outputPath);
        }
        catch (Exception ex)
        {
            _logger.Error($"[level-extract] extraction threw: {ex}");
            code = LevelExtractChannel.ResponseCode.Error;
        }

        _channel.Respond(code);
    }

    private LevelExtractChannel.ResponseCode Extract(string clusterPath, string outputPath)
    {
        switch (_extractor!.Extract(clusterPath, out List<ExtractedObject> objects))
        {
            case LevelExtractResult.Success:
                LevelPayloadWriter.Write(outputPath, clusterPath, objects, _fieldEffects!.Extract(clusterPath));
                return LevelExtractChannel.ResponseCode.Success;

            case LevelExtractResult.NoData:
                return LevelExtractChannel.ResponseCode.NoData;

            default:
                return LevelExtractChannel.ResponseCode.NotReady;
        }
    }
}
