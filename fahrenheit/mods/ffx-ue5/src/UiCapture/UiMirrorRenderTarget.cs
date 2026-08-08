using System;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Owns the D3D11 render target the mirrored UI is drawn into, and the cross-process-shared texture
// UE5's FFXBridge plugin imports by name; Publish copies the finished frame from one to the other.
internal sealed unsafe class UiMirrorRenderTarget
{
    private const uint Width  = 2560;
    private const uint Height = 1440;
    private const string SharedName = "FFX_UE5_UIMirror";

    private readonly FhLogger _logger;

    private ID3D11Device*           _device;
    private ID3D11Texture2D*        _drawTexture;
    private ID3D11Texture2D*        _sharedTexture;
    private ID3D11RenderTargetView* _renderTargetView;
    private nint                    _sharedHandle;

    public UiMirrorRenderTarget(FhLogger logger) => _logger = logger;

    public ID3D11Device*           Device           => _device;
    public ID3D11RenderTargetView* RenderTargetView => _renderTargetView;

    public bool EnsureCreated(ID3D11DeviceContext* deviceContext)
    {
        if (_renderTargetView != null) return true;

        ID3D11Device* device = GetOwningDevice(deviceContext);
        if (device == null) return false;

        ID3D11Texture2D* drawTexture = CreateTexture(device, sharable: false);
        ID3D11Texture2D* sharedTexture = drawTexture != null ? CreateTexture(device, sharable: true) : null;
        ID3D11RenderTargetView* renderTargetView =
            sharedTexture != null ? CreateRenderTargetView(device, drawTexture) : null;

        if (renderTargetView == null)
        {
            Release((nint)sharedTexture);
            Release((nint)drawTexture);
            Release((nint)device);
            return false;
        }

        ExportSharedHandle(sharedTexture);

        _device           = device;
        _drawTexture      = drawTexture;
        _sharedTexture    = sharedTexture;
        _renderTargetView = renderTargetView;
        return true;
    }

    public void Publish(ID3D11DeviceContext* deviceContext)
    {
        if (_sharedTexture == null || _drawTexture == null) return;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_sharedTexture, (ID3D11Resource*)_drawTexture);
    }

    private static void Release(nint resource)
    {
        if (resource != 0) FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
    }

    private ID3D11Device* GetOwningDevice(ID3D11DeviceContext* deviceContext)
    {
        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null)
            _logger.Warning("[ui-mirror] GetDevice returned null");
        return device;
    }

    private ID3D11Texture2D* CreateTexture(ID3D11Device* device, bool sharable)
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
            MiscFlags      = sharable
                ? D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED
                    | D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED_NTHANDLE
                : 0,
        };

        ID3D11Texture2D* texture = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D(device).fnptr!(device, &desc, null, &texture);
        if (hr != HRESULT.S_OK || texture == null)
        {
            _logger.Warning($"[ui-mirror] CreateTexture2D (sharable: {sharable}) failed: 0x{(uint)hr:X8}");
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
        if (!SharedResourceHandle.TryExport(
                (ID3D11Resource*)texture, SharedName, out _sharedHandle, out HRESULT hr))
        {
            _logger.Warning($"[ui-mirror] Sharing '{SharedName}' failed: 0x{(uint)hr:X8}");
        }
    }
}
