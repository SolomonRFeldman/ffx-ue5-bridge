using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Replays a vanilla draw into the mirror layer while leaving the game's own render untouched: the
// game still issues the draw itself once Fahrenheit chains past this event. The layer is what UE5
// displays, so a draw left unreplayed is a draw the player never sees.
internal sealed unsafe class SceneMirrorRenderer
{
    private readonly FhLogger _logger;
    private readonly SceneMirrorTarget _target;

    private bool _isReplaying;
    private int _framesDrawnForAnother;

    public SceneMirrorRenderer(FhLogger logger)
    {
        _logger = logger;
        _target = new SceneMirrorTarget(logger);
    }

    public bool IsReplaying => _isReplaying;

    public static bool ShouldMirror(FfxMainShader main) => main switch
    {
        FfxMainShader.ChrLit      => true,
        FfxMainShader.DefaultLit  => true,
        FfxMainShader.Water       => true,
        FfxMainShader.Ice         => true,
        FfxMainShader.UvAnimation => true,
        FfxMainShader.Prerendered => true,
        FfxMainShader.Chry0shadow => true,
        _                         => false,
    };

    public void Replay(
        ID3D11DeviceContext* deviceContext, nint gameRenderTargetView,
        uint indexCount, uint startIndexLocation, int baseVertexLocation)
    {
        if (!TryGetTargetSize(gameRenderTargetView, out uint width, out uint height)) return;
        if (!_target.EnsureCreated(deviceContext, width, height)) return;
        if (!MirrorFrame.TryGetSlot(out int slot)) return;

        _target.ClearOnce(deviceContext, slot);

        _isReplaying = true;
        try
        {
            using var borrowed = MirrorDrawScope.Capture(deviceContext);
            borrowed.BindMirror(_target.RenderTargetView(slot), _target.DepthStencilView, null);

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
                .fnptr!(deviceContext, indexCount, startIndexLocation, baseVertexLocation);
        }
        finally
        {
            _isReplaying = false;
        }
    }

    public void Publish(ID3D11DeviceContext* deviceContext, uint frameId, bool stepped)
    {
        MirrorFrameEnd end = MirrorFrame.Close(deviceContext, frameId, stepped);
        if (end == MirrorFrameEnd.DrawnForAnotherFrame && ++_framesDrawnForAnother % 30 == 1)
        {
            _logger.Warning(
                $"[scene-mirror] frame {frameId} was drawn into another frame's slot; not published ({_framesDrawnForAnother} so far)");
        }
    }

    private static bool TryGetTargetSize(nint renderTargetView, out uint width, out uint height)
    {
        width  = 0;
        height = 0;
        if (!ViewedTexture.TryDescribe(renderTargetView, out D3D11_TEXTURE2D_DESC desc)) return false;

        width  = desc.Width;
        height = desc.Height;
        return width > 0 && height > 0;
    }
}
