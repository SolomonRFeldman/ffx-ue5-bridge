using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Colour and depth for the mirrored vanilla layer, sized to whatever target FFX is drawing into: a frame's first
// replay takes a pool entry, replays draw colour into it and depth into a private buffer, copied into the entry when the
// frame ends. Depth is a plain R32_FLOAT copy, so UE5 never opens a depth-stencil texture. A frame with no replays takes
// no entry.
internal sealed unsafe class SceneMirrorTarget : IMirrorFrameLayer
{
    private const int Colour = 0;
    private const int Depth  = 1;

    private const uint  ClearDepthOnly = 1;   // Bot: D3D11_CLEAR_DEPTH
    private const float FarDepth       = 1.0f;

    private readonly FhLogger _logger;
    private readonly MirrorTexturePool _pool;

    private ID3D11Device*           _device;
    private ID3D11Texture2D*        _depthTexture;
    private ID3D11DepthStencilView* _depthStencilView;
    private uint _width;
    private uint _height;
    private int  _entry = MirrorTexturePool.NoEntry;
    private uint _deniedFrameId;

    public SceneMirrorTarget(FhLogger logger)
    {
        _logger = logger;
        _pool   = new MirrorTexturePool(logger, "scene mirror", MirrorFrame.MaxFramesInFlight,
            new MirrorPoolTexture("FFX_GPU_SceneMirrorColour_", DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM),
            new MirrorPoolTexture("FFX_GPU_SceneMirrorDepth_",  DXGI_FORMAT.DXGI_FORMAT_R32_FLOAT));
        MirrorFrame.AddLayer(this);
    }

    public ID3D11RenderTargetView* RenderTargetView => _pool.View(_entry, Colour);
    public ID3D11DepthStencilView* DepthStencilView => _depthStencilView;

    // Bot: Sized to the frame's screen, so the depth buffer follows FFX's swap chain when it resizes.
    public bool EnsureCreated(ID3D11DeviceContext* deviceContext, uint width, uint height)
    {
        if (_depthStencilView != null && width == _width && height == _height) return true;
        if (width == 0 || height == 0) return false;
        if (_device == null && !TryTakeDevice(deviceContext)) return false;

        ReleaseDepth();
        if (!EnsureDepthCreated(_device, width, height)) return false;

        _width  = width;
        _height = height;
        return true;
    }

    private bool TryTakeDevice(ID3D11DeviceContext* deviceContext)
    {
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

    private void ReleaseDepth()
    {
        GpuTexture.Release((nint)_depthStencilView);
        GpuTexture.Release((nint)_depthTexture);
        _depthStencilView = null;
        _depthTexture     = null;
    }

    // Bot: False when no entry is free. The first replay of a frame takes its entry and clears it to the game's own
    // clear colour, which the scene's blended edges fade into.
    public bool BeginReplay(ID3D11DeviceContext* deviceContext, uint frameId, ClearColour colour)
    {
        if (_entry != MirrorTexturePool.NoEntry) return true;
        if (_deniedFrameId == frameId) return false;

        _entry = _pool.Take(_device, frameId, _width, _height);
        if (_entry == MirrorTexturePool.NoEntry)
        {
            _deniedFrameId = frameId;
            MirrorFrame.MarkIncomplete();
            return false;
        }
        MirrorFrame.UseSceneEntry(_entry);

        float* rgba = stackalloc float[4] { colour.R, colour.G, colour.B, colour.A };
        _pool.Clear(deviceContext, _entry, Colour, rgba);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
            .fnptr!(deviceContext, _depthStencilView, ClearDepthOnly, FarDepth, 0);
        return true;
    }

    public void Finish(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        if (_entry != MirrorTexturePool.NoEntry)
        {
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
                .fnptr!(deviceContext, _pool.Texture(_entry, Depth), (ID3D11Resource*)_depthTexture);
        }
        _entry = MirrorTexturePool.NoEntry;
    }

    public void Abandon() => _entry = MirrorTexturePool.NoEntry;

    private bool EnsureDepthCreated(ID3D11Device* device, uint width, uint height)
    {
        _depthTexture = GpuTexture.Create(
            _logger, device, "mirror depth", width, height, DXGI_FORMAT.DXGI_FORMAT_D32_FLOAT,
            D3D11_BIND_FLAG.D3D11_BIND_DEPTH_STENCIL, shared: false);
        if (_depthTexture == null) return false;

        ID3D11DepthStencilView* depthView = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateDepthStencilView(device)
            .fnptr!(device, (ID3D11Resource*)_depthTexture, null, &depthView);
        if (hr != HRESULT.S_OK || depthView == null)
        {
            _logger.Warning($"[scene-mirror] CreateDepthStencilView failed: 0x{(uint)hr:X8}");
            GpuTexture.Release((nint)_depthTexture);
            _depthTexture = null;
            return false;
        }

        _depthStencilView = depthView;
        return true;
    }
}
