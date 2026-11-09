using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Colour and depth for the mirrored vanilla layer, sized to whatever target FFX is drawing into.
// Cleared once per frame; committed at Present into the ring slot of the frame's camera, so UE5 can
// render each of its frames with the camera and pixels of one single FFX frame.
internal sealed unsafe class SceneMirrorTarget
{
    private const uint  ClearDepthOnly = 1;   // Bot: D3D11_CLEAR_DEPTH
    private const float FarDepth       = 1.0f;

    private readonly FhLogger _logger;
    private readonly SceneMirrorRing _ring;

    private ID3D11Texture2D*        _colourTexture;
    private ID3D11RenderTargetView* _renderTargetView;
    private ID3D11Texture2D*        _depthTexture;
    private ID3D11DepthStencilView* _depthStencilView;
    private bool _clearedThisFrame;

    public SceneMirrorTarget(FhLogger logger)
    {
        _logger = logger;
        _ring   = new SceneMirrorRing(logger);
    }

    public ID3D11RenderTargetView* RenderTargetView => _renderTargetView;
    public ID3D11DepthStencilView* DepthStencilView => _depthStencilView;

    public bool EnsureCreated(ID3D11DeviceContext* deviceContext, uint width, uint height)
    {
        if (_renderTargetView != null) return true;
        if (width == 0 || height == 0) return false;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return false;

        try
        {
            if (CreateAttachments(device, width, height)) return true;

            Release();
            return false;
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    public void ClearOnce(ID3D11DeviceContext* deviceContext)
    {
        if (_clearedThisFrame || _renderTargetView == null) return;

        float* clearColour = stackalloc float[4];
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView(deviceContext)
            .fnptr!(deviceContext, _renderTargetView, clearColour);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
            .fnptr!(deviceContext, _depthStencilView, ClearDepthOnly, FarDepth, 0);

        _clearedThisFrame = true;
    }

    public void Publish(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        if (_renderTargetView == null) return;

        _ring.Publish(deviceContext, frameId, _colourTexture, _depthTexture);
        _clearedThisFrame = false;
    }

    // Bot: Drops what was drawn since the last publish; the next frame's first draw clears it.
    public void Discard() => _clearedThisFrame = false;

    private bool CreateAttachments(ID3D11Device* device, uint width, uint height)
    {
        _colourTexture = MirrorTexture.Create(
            _logger, device, "mirror colour", width, height, DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM,
            D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE,
            shared: false);
        if (_colourTexture == null) return false;

        _depthTexture = MirrorTexture.Create(
            _logger, device, "mirror depth", width, height, DXGI_FORMAT.DXGI_FORMAT_D32_FLOAT,
            D3D11_BIND_FLAG.D3D11_BIND_DEPTH_STENCIL, shared: false);
        if (_depthTexture == null) return false;

        ID3D11DepthStencilView* depthView = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateDepthStencilView(device)
            .fnptr!(device, (ID3D11Resource*)_depthTexture, null, &depthView);
        if (hr != HRESULT.S_OK || depthView == null)
        {
            _logger.Warning($"[scene-mirror] CreateDepthStencilView failed: 0x{(uint)hr:X8}");
            return false;
        }
        _depthStencilView = depthView;

        if (!_ring.EnsureCreated(device, width, height)) return false;

        ID3D11RenderTargetView* colourView = null;
        hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateRenderTargetView(device)
            .fnptr!(device, (ID3D11Resource*)_colourTexture, null, &colourView);
        if (hr != HRESULT.S_OK || colourView == null)
        {
            _logger.Warning($"[scene-mirror] CreateRenderTargetView failed: 0x{(uint)hr:X8}");
            return false;
        }
        _renderTargetView = colourView;

        _logger.Info(
            $"[scene-mirror] layer target created at {width}x{height}, {SceneMirrorRing.SlotCount} ring slots");
        return true;
    }

    private void Release()
    {
        MirrorTexture.Release((nint)_renderTargetView);
        MirrorTexture.Release((nint)_depthStencilView);
        MirrorTexture.Release((nint)_colourTexture);
        MirrorTexture.Release((nint)_depthTexture);

        _renderTargetView = null;
        _depthStencilView = null;
        _colourTexture    = null;
        _depthTexture     = null;
    }
}
