using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Fahrenheit entry point for FFX's frame layers: tags what FFX records with its layer, mirrors the layers that are
// FFX's own pixels, and tells UE5 the frame's layer order.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class UiMirrorModule : FhModule
{
    private readonly FrameLayerTagger _tagger;
    private readonly MirroredDrawRule _rule;
    private readonly FrameLayerTrack _layers;
    private readonly UiMirrorRenderer _uiMirror;

    public UiMirrorModule()
    {
        _tagger   = new FrameLayerTagger(_logger);
        _rule     = new MirroredDrawRule();
        var targets = new UiMirrorRenderTarget(_logger);
        _layers   = new FrameLayerTrack(_logger, _rule, targets);
        _uiMirror = new UiMirrorRenderer(_logger, _layers, targets);
    }

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        RenderingEvents.DrawIndexed.Subscribe(on_draw_indexed);
        RenderingEvents.Draw.Subscribe(on_draw);
        RenderingEvents.PixelShaderCreated.Subscribe(on_pixel_shader_created);
        RenderingEvents.PresentCalled.Subscribe(on_present_called);

        _tagger.Install(this);
        return true;
    }

    // Bot: Fahrenheit calls this between ImGui's NewFrame and its draws; its Present hook wraps ours, so ours runs
    // once ImGui has drawn.
    public override void render_imgui() => _layers.BeginImGuiOverlay();

    private void on_present_called(PresentCalledEventArgs e) => _layers.EndImGuiOverlay();

    private void on_pixel_shader_created(PixelShaderCreatedEventArgs e) => _rule.OnPixelShaderCreated(e);

    private void on_draw_indexed(DrawIndexedEventArgs e) => _uiMirror.OnDrawIndexed(e);

    private void on_draw(DrawEventArgs e) => _uiMirror.OnDraw(e);
}
