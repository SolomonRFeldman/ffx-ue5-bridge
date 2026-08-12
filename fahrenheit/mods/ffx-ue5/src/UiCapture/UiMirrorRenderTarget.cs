using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// The D3D11 render target the mirrored UI is drawn into.
internal sealed unsafe class UiMirrorRenderTarget
{
    private const uint Width  = 2560;
    private const uint Height = 1440;
    private const uint ClearDepthAndStencil = 3;

    private readonly FhLogger _logger;
    private readonly TexturePublisher _publisher;
    private readonly ID3D11RenderTargetView*[] _renderTargetViews =
        new ID3D11RenderTargetView*[TexturePublisher.BufferCount];

    private ID3D11DepthStencilView* _depthStencilView;
    private bool _clearedThisFrame;

    public UiMirrorRenderTarget(FhLogger logger, string sharedName)
    {
        _logger    = logger;
        _publisher = new TexturePublisher(logger, sharedName);
    }

    public ID3D11Device*           Device           => _publisher.Device;
    public ID3D11RenderTargetView* RenderTargetView => _renderTargetViews[_publisher.WriteIndex];

    // The mirror's own, never the game's: a replay writing into the game's buffer would change what
    // its own draw of the same element then tests against.
    public ID3D11DepthStencilView* DepthStencilView => _depthStencilView;

    public bool EnsureCreated(ID3D11DeviceContext* deviceContext)
    {
        if (_renderTargetViews[0] != null) return true;

        if (!_publisher.EnsureCreated(deviceContext, Width, Height, DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM))
            return false;

        for (uint buffer = 0; buffer < TexturePublisher.BufferCount; buffer++)
        {
            _renderTargetViews[buffer] = CreateRenderTargetView(_publisher.Device, _publisher.Texture(buffer));
            if (_renderTargetViews[buffer] == null) return false;
        }

        _depthStencilView = CreateDepthStencilView(_publisher.Device);
        return true;
    }

    public void ClearOnce(ID3D11DeviceContext* deviceContext)
    {
        if (_clearedThisFrame) return;

        float* clearColor = stackalloc float[4];
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView(deviceContext)
            .fnptr!(deviceContext, RenderTargetView, clearColor);

        if (_depthStencilView != null)
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
                .fnptr!(deviceContext, _depthStencilView, ClearDepthAndStencil, 1.0f, 0);

        _clearedThisFrame = true;
    }

    public void Publish()
    {
        _publisher.Commit();
        _clearedThisFrame = false;
    }

    private ID3D11DepthStencilView* CreateDepthStencilView(ID3D11Device* device)
    {
        var desc = new D3D11_TEXTURE2D_DESC
        {
            Width      = Width,
            Height     = Height,
            MipLevels  = 1,
            ArraySize  = 1,
            Format     = DXGI_FORMAT.DXGI_FORMAT_D24_UNORM_S8_UINT,
            SampleDesc = new DXGI_SAMPLE_DESC { Count = 1, Quality = 0 },
            Usage      = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags  = D3D11_BIND_FLAG.D3D11_BIND_DEPTH_STENCIL,
        };

        ID3D11Texture2D* texture = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D(device).fnptr!(device, &desc, null, &texture);
        if (hr != HRESULT.S_OK || texture == null)
        {
            _logger.Warning($"[ui-mirror] depth CreateTexture2D failed: 0x{(uint)hr:X8}");
            return null;
        }

        ID3D11DepthStencilView* depthStencilView = null;
        hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateDepthStencilView(device)
            .fnptr!(device, (ID3D11Resource*)texture, null, &depthStencilView);

        FfxD3D11Calls.ComRelease((nint)texture).fnptr!((nint)texture);

        if (hr != HRESULT.S_OK || depthStencilView == null)
        {
            _logger.Warning($"[ui-mirror] CreateDepthStencilView failed: 0x{(uint)hr:X8}");
            return null;
        }
        return depthStencilView;
    }

    private ID3D11RenderTargetView* CreateRenderTargetView(ID3D11Device* device, ID3D11Texture2D* texture)
    {
        ID3D11RenderTargetView* renderTargetView = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateRenderTargetView(device)
            .fnptr!(device, (ID3D11Resource*)texture, null, &renderTargetView);
        if (hr != HRESULT.S_OK || renderTargetView == null)
        {
            _logger.Warning($"[ui-mirror] CreateRenderTargetView failed: 0x{(uint)hr:X8}");
            return null;
        }
        return renderTargetView;
    }
}
