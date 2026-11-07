using System.IO;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Wires SceneDrawCapture into Fahrenheit's rendering events. Nothing here is asset- or
// shader-specific: the GPU has already resolved skinning, and textures are whatever was bound.
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class SceneCaptureModule : FhModule
{
    private readonly SceneDrawCapture _capture;
    private readonly SuppressionChannel _suppression = new();
    private readonly PlacementTimingProbe _placementTiming;

    public SceneCaptureModule()
    {
        _placementTiming = new PlacementTimingProbe(_logger);
        _capture = new SceneDrawCapture(_logger, _placementTiming);
    }

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _capture.Install(this);
        _suppression.Open(_logger);

        FhApi.Events.Common.Rendering.DrawIndexed.subscribe(on_draw_indexed);
        FhApi.Events.Common.Rendering.Draw.subscribe(on_draw);
        FhApi.Events.Common.Rendering.VertexShaderCreated.subscribe(on_vertex_shader_created);
        FhApi.Events.Common.Rendering.PixelShaderCreated.subscribe(on_pixel_shader_created);
        FhApi.Events.Common.Rendering.TextureCreated.subscribe(on_texture_created);
        FhApi.Events.Common.Rendering.PlatformBound.subscribe(on_platform_bound);
        FhApi.Events.Common.Rendering.PresentCalled.subscribe(on_present_called);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(_ => _placementTiming.OnPreUpdate());
        return true;
    }

    private void on_vertex_shader_created(VertexShaderCreatedEventArgs e)
    {
        _capture.OnVertexShaderCreated(e);
    }

    private void on_pixel_shader_created(PixelShaderCreatedEventArgs e)
    {
        _capture.OnPixelShaderCreated(e);
    }

    private void on_texture_created(TextureCreatedEventArgs e)
    {
        _capture.OnTextureCreated(e);
    }

    private void on_platform_bound(PlatformBoundEventArgs e)
    {
        _capture.OnPlatformBound(this, e);
    }

    private void on_draw(DrawEventArgs e)
    {
        _capture.OnDraw(e.BoundPixelShader);
    }

    private void on_draw_indexed(UiDrawIndexedEventArgs e)
    {
        var deviceContext = (ID3D11DeviceContext*)e.DeviceContext;

        _capture.OnDrawIndexed(
            deviceContext, e.IndexCount, e.StartIndexLocation, e.BaseVertexLocation, e.BoundPixelShader);
    }

    private void on_present_called(PresentCalledEventArgs e)
    {
        SyncTrace.Mark(SyncTraceEvent.FfxPresent);
        _capture.FinalizeAtPresent();
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        SyncTrace.Mark(SyncTraceEvent.FfxPostUpdate);
        _placementTiming.OnPostUpdate();
        if (_suppression.TryReadSnapshot(out var entries)) _capture.ApplySuppression(entries);

        _capture.OnGameUpdate();
        _capture.PublishEarlyFrame();
    }
}
