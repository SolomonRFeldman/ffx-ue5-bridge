using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Replays a vanilla draw into the mirror layer while leaving the game's own render untouched: the
// game still issues the draw itself once Fahrenheit chains past this event. The layer is what UE5
// displays, so a draw left unreplayed is a draw the player never sees.
internal sealed unsafe class SceneMirrorRenderer
{
    private readonly SceneMirrorTarget _target;

    private bool _isReplaying;

    public SceneMirrorRenderer(FhLogger logger) => _target = new SceneMirrorTarget(logger);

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

        _target.ClearOnce(deviceContext);

        _isReplaying = true;
        try
        {
            using var borrowed = MirrorDrawScope.Capture(deviceContext);
            borrowed.BindMirror(_target.RenderTargetView, _target.DepthStencilView, null);

            FhCall.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
                .fnptr!(deviceContext, indexCount, startIndexLocation, baseVertexLocation);
        }
        finally
        {
            _isReplaying = false;
        }
    }

    public void Publish(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        _target.ClearOnce(deviceContext);
        _target.Publish(deviceContext, frameId);
    }

    private static bool TryGetTargetSize(nint renderTargetView, out uint width, out uint height)
    {
        width  = 0;
        height = 0;
        if (renderTargetView == 0) return false;

        nint resource = 0;
        FfxD3D11Calls.D3D11_ID3D11View_GetResource(renderTargetView).fnptr!(renderTargetView, &resource);
        if (resource == 0) return false;

        try
        {
            D3D11_TEXTURE2D_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11Texture2D_GetDesc(resource).fnptr!(resource, &desc);

            width  = desc.Width;
            height = desc.Height;
            return width > 0 && height > 0;
        }
        finally
        {
            FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
        }
    }
}
