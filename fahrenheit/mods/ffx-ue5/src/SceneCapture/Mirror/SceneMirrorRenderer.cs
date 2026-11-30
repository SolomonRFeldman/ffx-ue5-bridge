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
    private readonly SceneMirrorDepthWrites _depthWrites;
    private readonly GameClearColours _clearColours;
    private readonly GameScreen _screen;

    private bool _isReplaying;
    private int _framesDrawnForAnother;

    public SceneMirrorRenderer(FhLogger logger, GameClearColours clearColours, GameScreen screen)
    {
        _logger = logger;
        _target = new SceneMirrorTarget(logger);
        _depthWrites = new SceneMirrorDepthWrites(logger);
        _clearColours = clearColours;
        _screen       = screen;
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
        nint gameDepthStencilState, uint stencilRef, bool drawsOwnSurface,
        uint indexCount, uint startIndexLocation, int baseVertexLocation)
    {
        if (!MirrorFrame.TryGetFrame(out uint frameId)) return;
        if (!TryGetTargetSize(gameRenderTargetView, out uint width, out uint height)) return;
        if (!_screen.Shows(frameId, width, height)) return;
        if (!_target.EnsureCreated(deviceContext, width, height)) return;
        if (!_target.BeginReplay(deviceContext, frameId, _clearColours.Of(gameRenderTargetView))) return;

        _isReplaying = true;
        try
        {
            using var borrowed = MirrorDrawScope.Capture(deviceContext);
            borrowed.BindMirror(_target.RenderTargetView, _target.DepthStencilView, null);

            nint replayDepthStencilState = drawsOwnSurface
                ? _depthWrites.ReplayStateFor(deviceContext, gameDepthStencilState)
                : gameDepthStencilState;
            bool swapsDepthState = replayDepthStencilState != gameDepthStencilState;
            if (swapsDepthState) SetDepthStencilState(deviceContext, replayDepthStencilState, stencilRef);

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
                .fnptr!(deviceContext, indexCount, startIndexLocation, baseVertexLocation);

            if (swapsDepthState) SetDepthStencilState(deviceContext, gameDepthStencilState, stencilRef);
        }
        finally
        {
            _isReplaying = false;
        }
    }

    public bool Publish(ID3D11DeviceContext* deviceContext, uint frameId, bool stepped)
    {
        MirrorFrameEnd end = MirrorFrame.Close(deviceContext, frameId, stepped);
        if (end == MirrorFrameEnd.DrawnForAnotherFrame && ++_framesDrawnForAnother % 30 == 1)
        {
            _logger.Warning(
                $"[scene-mirror] frame {frameId} was drawn under another frame's number; not published ({_framesDrawnForAnother} so far)");
        }
        return end == MirrorFrameEnd.Published;
    }

    private static void SetDepthStencilState(ID3D11DeviceContext* deviceContext, nint depthStencilState, uint stencilRef) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetDepthStencilState(deviceContext)
            .fnptr!(deviceContext, depthStencilState, stencilRef);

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
