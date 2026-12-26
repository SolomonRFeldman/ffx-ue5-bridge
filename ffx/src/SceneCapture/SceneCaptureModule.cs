using System.IO;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Wires SceneDrawCapture into RenderingEvents. Nothing here is asset- or
// shader-specific: the GPU has already resolved skinning, and textures are whatever was bound.
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class SceneCaptureModule : FhModule
{
    private readonly SceneDrawCapture _capture;
    private readonly StateReceiver<Suppression> _suppression = Ue5Channels.ReceiveState<Suppression>("ffx.suppression");

    public SceneCaptureModule()
    {
        _capture = new SceneDrawCapture(_logger);
    }

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _capture.Install(this);
        _suppression.Changed += ApplySuppression;

        RenderingEvents.DrawIndexed.Subscribe(on_draw_indexed);
        RenderingEvents.VertexShaderCreated.Subscribe(on_vertex_shader_created);
        RenderingEvents.PixelShaderCreated.Subscribe(on_pixel_shader_created);
        RenderingEvents.TextureCreated.Subscribe(on_texture_created);
        RenderingEvents.PlatformBound.Subscribe(on_platform_bound);
        RenderingEvents.PresentBound.Subscribe(on_present_bound);
        RenderingEvents.PresentCalled.Subscribe(on_present_called);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        GameUpdate.Ended += _capture.PublishActors;
        GameUpdate.Sent += _capture.PublishEarlyFrame;
        GameUpdate.Skipped += _capture.PublishSkippedFrame;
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

    private void on_present_bound(PlatformBoundEventArgs e)
    {
        _capture.OnPresentBound(this, e);
    }

    private void on_draw_indexed(DrawIndexedEventArgs e)
    {
        var deviceContext = (ID3D11DeviceContext*)e.DeviceContext;

        _capture.OnDrawIndexed(
            deviceContext, e.IndexCount, e.StartIndexLocation, e.BaseVertexLocation, e.BoundPixelShader);
    }

    private void on_present_called(PresentCalledEventArgs e)
    {
        _capture.FinalizeAtPresent();
    }

    private void on_post_update(UpdateLoopEventArgs e) => _capture.OnGameUpdate();

    // Bot: Once UE5 stops playing, what it last left out stays so, ready for its next session.
    private void ApplySuppression()
    {
        if (_suppression.TryGet(out Suppression suppression)) _capture.ApplySuppression(suppression);
    }
}
