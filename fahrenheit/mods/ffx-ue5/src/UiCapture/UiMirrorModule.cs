using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Fahrenheit entry point: wires DrawIndexed/PixelShaderCreated events to UiShaderClassifier and
// UiMirrorRenderer to mirror FFX's 2D UI into a texture UE5 imports and displays.
[FhLoad(FhGameId.FFX)]
public sealed class UiMirrorModule : FhModule
{
    private readonly UiShaderClassifier _shaderClassifier = new();
    private readonly UiMirrorRenderer _renderer;

    public UiMirrorModule() => _renderer = new UiMirrorRenderer(_logger);

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        FhApi.Events.Common.Rendering.DrawIndexed.subscribe(on_draw_indexed);
        FhApi.Events.Common.Rendering.PixelShaderCreated.subscribe(on_pixel_shader_created);
        return true;
    }

    private void on_pixel_shader_created(PixelShaderCreatedEventArgs e) => _shaderClassifier.OnPixelShaderCreated(e);

    private void on_draw_indexed(UiDrawIndexedEventArgs e)
    {
        if (_renderer.IsDrawing) return;
        if (!_shaderClassifier.ShouldMirror(e.BoundPixelShader)) return;

        _renderer.Draw(e);
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        if (FhGlobal.game_id != FhGameId.FFX) return;
        _renderer.BeginFrame();
    }
}
