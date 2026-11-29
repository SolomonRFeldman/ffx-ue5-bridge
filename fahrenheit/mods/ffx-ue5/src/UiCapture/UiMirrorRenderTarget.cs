using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: The D3D11 render targets the mirrored UI is drawn into: a ring of shared textures UE5 opens by name, one per
// MirrorFrame slot, so UE5 shows the UI of the frame it paired its camera with.
internal sealed unsafe class UiMirrorRenderTarget : IMirrorFrameLayer
{
    private const uint Width  = 2560;
    private const uint Height = 1440;
    private const uint ClearDepthAndStencil = 3;

    private const int NoSlot = -1;

    private readonly FhLogger _logger;
    private readonly SharedRenderTargetRing _ring;

    private ID3D11Device*           _device;
    private ID3D11DepthStencilView* _depthStencilView;
    private int _clearedSlot = NoSlot;

    public UiMirrorRenderTarget(FhLogger logger, string sharedNameBase)
    {
        _logger = logger;
        _ring   = new SharedRenderTargetRing(logger, sharedNameBase, DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM);
        MirrorFrame.AddLayer(this);
    }

    public ID3D11Device* Device => _device;

    public ID3D11RenderTargetView* RenderTargetView(int slot) => _ring.View(slot);

    // The mirror's own, never the game's: a replay writing into the game's buffer would change what
    // its own draw of the same element then tests against.
    public ID3D11DepthStencilView* DepthStencilView => _depthStencilView;

    public bool EnsureCreated(ID3D11DeviceContext* deviceContext)
    {
        if (_device != null) return true;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return false;

        if (!MirrorFrame.EnsureFenceCreated(_logger, device) || !_ring.EnsureCreated(device, Width, Height))
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
            return false;
        }

        _device           = device;
        _depthStencilView = CreateDepthStencilView(device);
        return true;
    }

    public void ClearOnce(ID3D11DeviceContext* deviceContext, int slot)
    {
        if (_clearedSlot == slot || !_ring.IsCreated) return;

        float* clearColor = stackalloc float[4];
        _ring.Clear(deviceContext, slot, clearColor);

        if (_depthStencilView != null)
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
                .fnptr!(deviceContext, _depthStencilView, ClearDepthAndStencil, 1.0f, 0);

        _clearedSlot = slot;
    }

    public void Finish(ID3D11DeviceContext* deviceContext, int slot, uint frameId)
    {
        ClearOnce(deviceContext, slot);
        _clearedSlot = NoSlot;
    }

    public void Abandon() => _clearedSlot = NoSlot;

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
}
