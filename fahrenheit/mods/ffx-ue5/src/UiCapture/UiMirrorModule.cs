using System.IO;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Fahrenheit entry point for the 2D layers UE5 draws over its own frame.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class UiMirrorModule : FhModule
{
    private readonly UiDrawFilter _filter;
    private readonly UiMirrorRenderer _uiMirror;

    public UiMirrorModule()
    {
        _filter   = new UiDrawFilter(_logger);
        _uiMirror = new UiMirrorRenderer(_logger, _filter);
    }

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        RenderingEvents.DrawIndexed.Subscribe(on_draw_indexed);
        RenderingEvents.Draw.Subscribe(on_draw);
        RenderingEvents.TextureCreated.Subscribe(on_texture_created);
        RenderingEvents.PixelShaderCreated.Subscribe(on_pixel_shader_created);
        RenderingEvents.PresentCalled.Subscribe(on_present_called);

        _filter.Install(this);
        return true;
    }

    // Bot: Fahrenheit calls this between ImGui's NewFrame and its draws; its Present hook wraps ours, so ours runs
    // once ImGui has drawn.
    public override void render_imgui() => _filter.BeginImGuiOverlay();

    private void on_present_called(PresentCalledEventArgs e) => _filter.EndImGuiOverlay();

    private void on_texture_created(TextureCreatedEventArgs e) => _filter.OnTextureCreated(e);

    private void on_pixel_shader_created(PixelShaderCreatedEventArgs e) => _filter.OnPixelShaderCreated(e);

    private void on_draw_indexed(DrawIndexedEventArgs e) => _uiMirror.OnDrawIndexed(e);

    private void on_draw(DrawEventArgs e) => _uiMirror.OnDraw(e);
}
