using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Colour and depth for the mirrored vanilla layer, sized to whatever target FFX is drawing into: replays draw colour
// into the ring slot of the frame being drawn and depth into a private buffer, copied into the slot when the frame ends.
// A frame with no replays only clears its slot.
internal sealed unsafe class SceneMirrorTarget : IMirrorFrameLayer
{
    private const uint  ClearDepthOnly = 1;   // Bot: D3D11_CLEAR_DEPTH
    private const float FarDepth       = 1.0f;

    private const int NoSlot = -1;

    private readonly FhLogger _logger;
    private readonly SceneMirrorRing _ring;

    private ID3D11Texture2D*        _depthTexture;
    private ID3D11DepthStencilView* _depthStencilView;
    private int _drawnSlot = NoSlot;

    public SceneMirrorTarget(FhLogger logger)
    {
        _logger = logger;
        _ring   = new SceneMirrorRing(logger);
        MirrorFrame.AddLayer(this);
    }

    private bool IsCreated => _ring.IsCreated && _depthStencilView != null;

    public ID3D11RenderTargetView* RenderTargetView(int slot) => _ring.ColourView(slot);
    public ID3D11DepthStencilView* DepthStencilView => _depthStencilView;

    public bool EnsureCreated(ID3D11DeviceContext* deviceContext, uint width, uint height)
    {
        if (IsCreated) return true;
        if (width == 0 || height == 0) return false;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return false;

        try
        {
            return MirrorFrame.EnsureFenceCreated(_logger, device)
                && _ring.EnsureCreated(device, width, height)
                && EnsureDepthCreated(device, width, height);
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    // Bot: From the game's own clear colour, which the scene's blended edges fade into.
    public void ClearOnce(ID3D11DeviceContext* deviceContext, int slot, ClearColour colour)
    {
        if (_drawnSlot == slot || !IsCreated) return;

        _ring.ClearColour(deviceContext, slot, colour);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
            .fnptr!(deviceContext, _depthStencilView, ClearDepthOnly, FarDepth, 0);

        _drawnSlot = slot;
    }

    public void Finish(ID3D11DeviceContext* deviceContext, int slot, uint frameId)
    {
        if (!IsCreated) return;

        if (_drawnSlot == slot)
        {
            _ring.PublishDepth(deviceContext, slot, _depthTexture);
        }
        else
        {
            _ring.ClearColour(deviceContext, slot, ClearColour.Transparent);
            _ring.ClearDepth(deviceContext, slot);
        }
        _drawnSlot = NoSlot;
    }

    public void Abandon() => _drawnSlot = NoSlot;

    private bool EnsureDepthCreated(ID3D11Device* device, uint width, uint height)
    {
        if (_depthStencilView != null) return true;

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
            MirrorTexture.Release((nint)_depthTexture);
            _depthTexture = null;
            return false;
        }

        _depthStencilView = depthView;
        return true;
    }
}
