using System;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Owns the private, cross-process-shared D3D11 render target that UE5's FFXBridge plugin imports
// by name to display FFX's mirrored UI.
internal sealed unsafe class UiMirrorRenderTarget
{
    private const uint Width  = 2560;
    private const uint Height = 1440;
    private const string SharedName = "FFX_UE5_UIMirror";
    private const uint GenericAllAccess = 0x10000000;

    private static readonly Guid IID_IDXGIResource1 = new("30961379-4609-4a41-998e-54fe567ee0c1");

    private readonly FhLogger _logger;

    private ID3D11Device*           _device;
    private ID3D11Texture2D*        _texture;
    private ID3D11RenderTargetView* _renderTargetView;

    public UiMirrorRenderTarget(FhLogger logger) => _logger = logger;

    public ID3D11Device*           Device           => _device;
    public ID3D11RenderTargetView* RenderTargetView => _renderTargetView;

    public bool EnsureCreated(ID3D11DeviceContext* deviceContext)
    {
        if (_renderTargetView != null) return true;

        ID3D11Device* device = GetOwningDevice(deviceContext);
        if (device == null) return false;

        ID3D11Texture2D* texture = CreateSharedTexture(device);
        if (texture == null)
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
            return false;
        }

        ID3D11RenderTargetView* renderTargetView = CreateRenderTargetView(device, texture);
        if (renderTargetView == null)
        {
            FfxD3D11Calls.ComRelease((nint)texture).fnptr!((nint)texture);
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
            return false;
        }

        ExportSharedHandle(texture);

        _device           = device;
        _texture          = texture;
        _renderTargetView = renderTargetView;
        return true;
    }

    private ID3D11Device* GetOwningDevice(ID3D11DeviceContext* deviceContext)
    {
        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null)
            _logger.Warning("[ui-mirror] GetDevice returned null");
        return device;
    }

    private ID3D11Texture2D* CreateSharedTexture(ID3D11Device* device)
    {
        var desc = new D3D11_TEXTURE2D_DESC
        {
            Width          = Width,
            Height         = Height,
            MipLevels      = 1,
            ArraySize      = 1,
            Format         = DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM,
            SampleDesc     = new DXGI_SAMPLE_DESC { Count = 1, Quality = 0 },
            Usage          = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags      = D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE,
            CPUAccessFlags = 0,
            MiscFlags      = D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED
                            | D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED_NTHANDLE,
        };

        ID3D11Texture2D* texture = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D(device).fnptr!(device, &desc, null, &texture);
        if (hr != HRESULT.S_OK || texture == null)
        {
            _logger.Warning($"[ui-mirror] CreateTexture2D failed: 0x{(uint)hr:X8}");
            return null;
        }
        return texture;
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

    private void ExportSharedHandle(ID3D11Texture2D* texture)
    {
        Guid iid = IID_IDXGIResource1;
        void* dxgiResource = null;
        int qiHr = FfxD3D11Calls.ComQueryInterface((nint)texture).fnptr!((nint)texture, &iid, &dxgiResource);
        if (qiHr < 0 || dxgiResource == null)
        {
            _logger.Warning($"[ui-mirror] QueryInterface(IDXGIResource1) failed: 0x{qiHr:X8}");
            return;
        }

        HRESULT hr;
        nint sharedHandle = 0;
        fixed (char* name = SharedName)
        {
            hr = FfxD3D11Calls.DXGI_IDXGIResource1_CreateSharedHandle((nint)dxgiResource)
                .fnptr!((nint)dxgiResource, 0, GenericAllAccess, name, &sharedHandle);
        }
        FfxD3D11Calls.ComRelease((nint)dxgiResource).fnptr!((nint)dxgiResource);

        if (hr != HRESULT.S_OK || sharedHandle == 0)
            _logger.Warning($"[ui-mirror] CreateSharedHandle failed: 0x{(uint)hr:X8}");
    }
}
