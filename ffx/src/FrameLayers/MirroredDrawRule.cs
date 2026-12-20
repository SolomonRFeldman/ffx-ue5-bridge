using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Which of a layer's draws the mirror re-issues, by the layer's kind. The movie and the 2D interface are FFX's
// own pixels throughout; the scene, the fade and the battle swirl's snapshot and glass are UE5's to draw.
internal sealed unsafe class MirroredDrawRule
{
    private readonly MainShaderResolver _mains = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e) => _mains.OnPixelShaderCreated(e);

    public bool Mirrors(FrameLayerKind kind, ID3D11DeviceContext* deviceContext, nint pixelShader) => kind switch
    {
        FrameLayerKind.Movie     => true,
        // Bot: Iggy builds masks and cached surfaces offscreen and composites them; only its main-target draws show.
        FrameLayerKind.Interface => IggyDrawProbe.Classify(deviceContext) != IggyDraw.Offscreen,
        FrameLayerKind.Overlay   => IggyDrawProbe.Classify(deviceContext) == IggyDraw.MainTarget,
        // Bot: A UI room's painted layers are interface.
        FrameLayerKind.Scene     => FfxUiRooms.UiScreenActive && _mains.Resolve(pixelShader) == FfxMainShader.Prerendered,
        _                        => false,
    };

    // Bot: Asked of the draws the mirror leaves. UE5 draws the effects of the transparent pass and the distortions in
    // their layers' places, and its world shows where the scene is. In a UI room only a 3D model, such as the airship
    // map's land, brings the world in; screen filters don't.
    public bool IsDrawnByUe5(FrameLayerKind kind, nint pixelShader) => kind switch
    {
        FrameLayerKind.Snapshot or FrameLayerKind.Transparent or FrameLayerKind.Distortion => true,
        FrameLayerKind.Scene => !FfxUiRooms.UiScreenActive || SceneMirrorRenderer.ShouldMirror(_mains.Resolve(pixelShader)),
        _                    => false,
    };
}
