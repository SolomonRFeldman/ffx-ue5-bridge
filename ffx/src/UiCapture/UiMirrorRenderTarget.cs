using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: The D3D11 render targets mirrored frame layers are drawn into, at the frame's screen size: each layer of a frame
// takes an entry of a shared texture pool UE5 opens by name. The layers share one depth-stencil, cleared as each layer
// starts, since a layer's draws all come before the next layer's.
internal sealed unsafe class UiMirrorRenderTarget
{
    private const uint ClearDepthAndStencil = 3;
    private const int  Colour = 0;

    private readonly FhLogger _logger;
    private readonly MirrorTexturePool _pool;

    private ID3D11Device*           _device;
    private ID3D11DepthStencilView* _depthStencilView;
    private uint _depthWidth;
    private uint _depthHeight;

    public UiMirrorRenderTarget(FhLogger logger)
    {
        _logger = logger;
        _pool   = new MirrorTexturePool(logger, "frame layers", MirrorFrame.MaxFramesInFlight * FrameLayerTrack.TextureCount,
            new MirrorPoolTexture("FFX_UE5_FrameLayer_", DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM));
    }

    public ID3D11Device* Device => _device;

    public ID3D11RenderTargetView* RenderTargetView(int entry) => _pool.View(entry, Colour);

    // Bot: The mirror's own, never the game's: a replay writing into the game's buffer would change what
    // its own draw of the same element then tests against.
    public ID3D11DepthStencilView* DepthStencilView => _depthStencilView;

    // Bot: A cleared entry for a layer of frame frameId, or MirrorTexturePool.NoEntry when none is free.
    public int Take(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        uint width  = MirrorFrame.ScreenWidth;
        uint height = MirrorFrame.ScreenHeight;
        if (width == 0 || height == 0 || !EnsureCreated(deviceContext)) return MirrorTexturePool.NoEntry;
        EnsureDepthSized(width, height);

        int entry = _pool.Take(_device, frameId, width, height);
        if (entry == MirrorTexturePool.NoEntry) return entry;

        float* transparent = stackalloc float[4];
        _pool.Clear(deviceContext, entry, Colour, transparent);
        if (_depthStencilView != null)
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
                .fnptr!(deviceContext, _depthStencilView, ClearDepthAndStencil, 1.0f, 0);
        return entry;
    }

    private bool EnsureCreated(ID3D11DeviceContext* deviceContext)
    {
        if (_device != null) return true;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return false;

        if (!MirrorFrame.EnsureFenceCreated(_logger, device))
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
            return false;
        }

        _device = device;
        return true;
    }

    // Bot: Made once per size: a failed one leaves the layers without depth until the size changes.
    private void EnsureDepthSized(uint width, uint height)
    {
        if (width == _depthWidth && height == _depthHeight) return;

        GpuTexture.Release((nint)_depthStencilView);
        _depthStencilView = CreateDepthStencilView(_device, width, height);
        _depthWidth  = width;
        _depthHeight = height;
    }

    private ID3D11DepthStencilView* CreateDepthStencilView(ID3D11Device* device, uint width, uint height)
    {
        ID3D11Texture2D* texture = GpuTexture.Create(
            _logger, device, "ui-mirror depth", width, height, DXGI_FORMAT.DXGI_FORMAT_D24_UNORM_S8_UINT,
            D3D11_BIND_FLAG.D3D11_BIND_DEPTH_STENCIL, shared: false);
        if (texture == null) return null;

        ID3D11DepthStencilView* depthStencilView = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateDepthStencilView(device)
            .fnptr!(device, (ID3D11Resource*)texture, null, &depthStencilView);

        GpuTexture.Release((nint)texture);

        if (hr != HRESULT.S_OK || depthStencilView == null)
        {
            _logger.Warning($"[ui-mirror] CreateDepthStencilView failed: 0x{(uint)hr:X8}");
            return null;
        }
        return depthStencilView;
    }
}
