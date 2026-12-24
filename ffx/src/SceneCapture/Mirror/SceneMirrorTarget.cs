using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Colour and depth for the mirrored vanilla layer, sized to whatever target FFX is drawing into: a frame's first
// replay takes a pool entry, replays draw colour into it and depth into a private buffer, copied into the entry when the
// frame ends. Depth is a plain R32_FLOAT copy, so UE5 never opens a depth-stencil texture. A frame with no replays takes
// no entry. Blended draws, mostly made after the opaque ones, and the transparent pass go into the colour as FFX
// draws them, for where UE5 shows FFX's own surfaces, and into the entry's transparent textures, for where they lie over
// UE5's: premultiplied colour with its coverage in alpha, and the nearest transparent surface's depth, which starts as
// the opaque depth. Refraction water goes into the water textures instead of the transparent colour: its colour over
// black and over white, whose alpha is 0 where a draw fades. The opaque depth is set aside as the first of them
// begins, as they go on testing against and writing into it as FFX's own do; opaque draws that come after them (a
// painted room's characters) are added to it. The layers' replays test and write a copy of it of their own, the same
// way, so each draw's replay into the colour can hide its own far side from itself as FFX's does. The drawn depth is
// FFX's own as its scene ends, blended draws and all: what FFX tests its effects against. Only an unblended
// draw that tests depth without writing it would add to it, and none has been seen.
internal sealed unsafe class SceneMirrorTarget : IMirrorFrameLayer
{
    private const int Colour            = 0;
    private const int Depth             = 1;
    private const int TransparentColour = 2;
    private const int TransparentDepth  = 3;
    private const int WaterOverBlack    = 4;
    private const int WaterOverWhite    = 5;
    private const int DrawnDepth        = 6;

    private const uint  ClearDepthOnly = 1;   // Bot: D3D11_CLEAR_DEPTH
    private const float FarDepth       = 1.0f;

    private readonly FhLogger _logger;
    private readonly MirrorTexturePool _pool;

    private ID3D11Device*           _device;
    private ID3D11Texture2D*        _depthTexture;
    private ID3D11DepthStencilView* _depthStencilView;
    private ID3D11Texture2D*        _opaqueDepthTexture;
    private ID3D11DepthStencilView* _opaqueDepthStencilView;
    private ID3D11Texture2D*        _transparentDepthTexture;
    private ID3D11DepthStencilView* _transparentDepthStencilView;
    private ID3D11Texture2D*        _layerDepthTexture;
    private ID3D11DepthStencilView* _layerDepthStencilView;
    private nint _layerDepthTextureView;
    private bool _transparentBegun;
    private uint _width;
    private uint _height;
    private int  _entry = MirrorTexturePool.NoEntry;
    private uint _deniedFrameId;

    public SceneMirrorTarget(FhLogger logger)
    {
        _logger = logger;
        _pool   = new MirrorTexturePool(logger, "scene mirror", MirrorFrame.MaxFramesInFlight,
            new MirrorPoolTexture("FFX_GPU_SceneMirrorColour_", DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM),
            new MirrorPoolTexture("FFX_GPU_SceneMirrorDepth_",  DXGI_FORMAT.DXGI_FORMAT_R32_FLOAT),
            new MirrorPoolTexture("FFX_GPU_SceneMirrorTransparent_", DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM),
            new MirrorPoolTexture("FFX_GPU_SceneMirrorTransparentDepth_", DXGI_FORMAT.DXGI_FORMAT_R32_FLOAT),
            new MirrorPoolTexture("FFX_GPU_SceneMirrorWaterOverBlack_", DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM),
            new MirrorPoolTexture("FFX_GPU_SceneMirrorWaterOverWhite_", DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM),
            new MirrorPoolTexture("FFX_GPU_SceneMirrorDrawnDepth_", DXGI_FORMAT.DXGI_FORMAT_R32_FLOAT));
        MirrorFrame.AddLayer(this);
    }

    public ID3D11RenderTargetView* RenderTargetView => _pool.View(_entry, Colour);
    public ID3D11Resource* ColourTexture => _pool.Texture(_entry, Colour);
    public ID3D11RenderTargetView* WaterOverBlackRenderTargetView => _pool.View(_entry, WaterOverBlack);
    public ID3D11RenderTargetView* WaterOverWhiteRenderTargetView => _pool.View(_entry, WaterOverWhite);
    public ID3D11DepthStencilView* DepthStencilView => _depthStencilView;
    public ID3D11DepthStencilView* OpaqueDepthStencilView => _opaqueDepthStencilView;
    public ID3D11RenderTargetView* TransparentRenderTargetView => _pool.View(_entry, TransparentColour);
    public ID3D11DepthStencilView* TransparentDepthStencilView => _transparentDepthStencilView;
    public ID3D11DepthStencilView* LayerDepthStencilView => _layerDepthStencilView;
    public nint LayerDepthTexture => _layerDepthTextureView;
    public bool TransparentBegun => _transparentBegun;
    public uint Width => _width;
    public uint Height => _height;

    // Bot: Sized to the frame's screen, so the depth buffer follows FFX's swap chain when it resizes.
    public bool EnsureCreated(ID3D11DeviceContext* deviceContext, uint width, uint height)
    {
        if (_depthStencilView != null && width == _width && height == _height) return true;
        if (width == 0 || height == 0) return false;
        if (_device == null && !TryTakeDevice(deviceContext)) return false;

        ReleaseDepth();
        if (!TryCreateDepth(_device, width, height, out _depthTexture, out _depthStencilView)) return false;
        if (!TryCreateDepth(_device, width, height, out _opaqueDepthTexture, out _opaqueDepthStencilView)
            || !TryCreateDepth(_device, width, height, out _transparentDepthTexture, out _transparentDepthStencilView)
            || !TryCreateDepth(_device, width, height, out _layerDepthTexture, out _layerDepthStencilView)
            || !TryCreateDepthTextureView(_device, _layerDepthTexture, out _layerDepthTextureView))
        {
            ReleaseDepth();
            return false;
        }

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
        GpuTexture.Release((nint)_opaqueDepthStencilView);
        GpuTexture.Release((nint)_opaqueDepthTexture);
        GpuTexture.Release((nint)_transparentDepthStencilView);
        GpuTexture.Release((nint)_transparentDepthTexture);
        GpuTexture.Release(_layerDepthTextureView);
        GpuTexture.Release((nint)_layerDepthStencilView);
        GpuTexture.Release((nint)_layerDepthTexture);
        _depthStencilView            = null;
        _depthTexture                = null;
        _opaqueDepthStencilView      = null;
        _opaqueDepthTexture          = null;
        _transparentDepthStencilView = null;
        _transparentDepthTexture     = null;
        _layerDepthStencilView       = null;
        _layerDepthTexture           = null;
        _layerDepthTextureView       = 0;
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
        float* uncovered = stackalloc float[4] { 0.0f, 0.0f, 0.0f, 0.0f };
        _pool.Clear(deviceContext, _entry, TransparentColour, uncovered);
        _pool.Clear(deviceContext, _entry, WaterOverBlack, uncovered);
        float* noneFading = stackalloc float[4] { 0.0f, 0.0f, 0.0f, 1.0f };
        _pool.Clear(deviceContext, _entry, WaterOverWhite, noneFading);
        _transparentBegun = false;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearDepthStencilView(deviceContext)
            .fnptr!(deviceContext, _depthStencilView, ClearDepthOnly, FarDepth, 0);
        return true;
    }

    public void BeginTransparent(ID3D11DeviceContext* deviceContext)
    {
        if (_transparentBegun) return;
        _transparentBegun = true;
        MirrorFrame.MarkSceneTransparentDrawn();

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_opaqueDepthTexture, (ID3D11Resource*)_depthTexture);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_transparentDepthTexture, (ID3D11Resource*)_depthTexture);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_layerDepthTexture, (ID3D11Resource*)_depthTexture);
    }

    public void Finish(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        if (_entry != MirrorTexturePool.NoEntry)
        {
            Publish(deviceContext, Depth, _transparentBegun ? _opaqueDepthTexture : _depthTexture);
            if (_transparentBegun)
            {
                Publish(deviceContext, TransparentDepth, _transparentDepthTexture);
                Publish(deviceContext, DrawnDepth, _depthTexture);
            }
        }
        _entry = MirrorTexturePool.NoEntry;
    }

    private void Publish(ID3D11DeviceContext* deviceContext, int texture, ID3D11Texture2D* depth) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, _pool.Texture(_entry, texture), (ID3D11Resource*)depth);

    public void Abandon() => _entry = MirrorTexturePool.NoEntry;

    private bool TryCreateDepth(
        ID3D11Device* device, uint width, uint height, out ID3D11Texture2D* texture, out ID3D11DepthStencilView* view)
    {
        view    = null;
        texture = GpuTexture.Create(
            _logger, device, "mirror depth", width, height, DXGI_FORMAT.DXGI_FORMAT_R32_TYPELESS,
            D3D11_BIND_FLAG.D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE, shared: false);
        if (texture == null) return false;

        var desc = new D3D11_DEPTH_STENCIL_VIEW_DESC
        {
            Format        = DXGI_FORMAT.DXGI_FORMAT_D32_FLOAT,
            ViewDimension = D3D11_DSV_DIMENSION.D3D11_DSV_DIMENSION_TEXTURE2D,
        };
        ID3D11DepthStencilView* depthView = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateDepthStencilView(device)
            .fnptr!(device, (ID3D11Resource*)texture, &desc, &depthView);
        if (hr != HRESULT.S_OK || depthView == null)
        {
            _logger.Warning($"[scene-mirror] CreateDepthStencilView failed: 0x{(uint)hr:X8}");
            GpuTexture.Release((nint)texture);
            texture = null;
            return false;
        }

        view = depthView;
        return true;
    }

    private bool TryCreateDepthTextureView(ID3D11Device* device, ID3D11Texture2D* texture, out nint view)
    {
        var desc = new D3D11_SHADER_RESOURCE_VIEW_DESC
        {
            Format        = DXGI_FORMAT.DXGI_FORMAT_R32_FLOAT,
            ViewDimension = D3D_SRV_DIMENSION.D3D11_SRV_DIMENSION_TEXTURE2D,
        };
        desc.Anonymous.Texture2D.MipLevels = 1;

        nint created = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateShaderResourceView(device)
            .fnptr!(device, (ID3D11Resource*)texture, &desc, &created);
        view = created;
        if (hr == HRESULT.S_OK && created != 0) return true;

        _logger.Warning($"[scene-mirror] could not make the layer depth's texture view: 0x{(uint)hr:X8}");
        return false;
    }
}
