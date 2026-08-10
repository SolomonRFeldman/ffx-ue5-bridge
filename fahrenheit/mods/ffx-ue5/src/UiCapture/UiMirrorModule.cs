using System.IO;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Fahrenheit entry point for the 2D layers UE5 draws over its own frame.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class UiMirrorModule : FhModule
{
    private readonly UiDrawFilter _filter;
    private readonly UiMirrorRenderer _uiMirror;

    private ID3D11DeviceContext* _lastDeviceContext;

    public UiMirrorModule()
    {
        _filter   = new UiDrawFilter(_logger);
        _uiMirror = new UiMirrorRenderer(_logger, _filter);
    }

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        FhApi.Events.Common.Rendering.PresentCalled.subscribe(on_present_called);
        FhApi.Events.Common.Rendering.DrawIndexed.subscribe(on_draw_indexed);
        FhApi.Events.Common.Rendering.Draw.subscribe(on_draw);
        FhApi.Events.Common.Rendering.TextureCreated.subscribe(on_texture_created);
        FhApi.Events.Common.Rendering.PixelShaderCreated.subscribe(on_pixel_shader_created);

        _filter.Install(this);
        return true;
    }

    private void on_texture_created(TextureCreatedEventArgs e) => _filter.OnTextureCreated(e);

    private void on_pixel_shader_created(PixelShaderCreatedEventArgs e) => _filter.OnPixelShaderCreated(e);

    private void on_draw_indexed(UiDrawIndexedEventArgs e)
    {
        _lastDeviceContext = (ID3D11DeviceContext*)e.DeviceContext;
        _uiMirror.OnDrawIndexed(e);
    }

    private void on_draw(DrawEventArgs e)
    {
        _lastDeviceContext = (ID3D11DeviceContext*)e.DeviceContext;
        _uiMirror.OnDraw(e);
    }

    private void on_present_called(PresentCalledEventArgs e)
    {
        _uiMirror.Publish(_lastDeviceContext);
    }
}
