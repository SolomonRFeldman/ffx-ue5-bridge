using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Publishes a staging texture to a shared one UE5 opens by name, in a single copy the caller makes
// once the frame is complete, so a consumer never reads a half-built frame.
internal sealed unsafe class TexturePublisher
{
    private readonly FhLogger _logger;
    private readonly string _sharedName;

    private ID3D11Device*    _device;
    private ID3D11Texture2D* _stagingTexture;
    private ID3D11Texture2D* _publishedTexture;
    private nint             _sharedHandle;

    public TexturePublisher(FhLogger logger, string sharedName)
    {
        _logger     = logger;
        _sharedName = sharedName;
    }

    public ID3D11Device*    Device         => _device;
    public ID3D11Texture2D* StagingTexture => _stagingTexture;

    public bool EnsureCreated(
        ID3D11DeviceContext* deviceContext, uint width, uint height, DXGI_FORMAT format)
    {
        if (_publishedTexture != null) return true;

        ID3D11Device* device = GetOwningDevice(deviceContext);
        if (device == null) return false;

        ID3D11Texture2D* staging   = CreateTexture(device, width, height, format, sharable: false);
        ID3D11Texture2D* published = staging != null
            ? CreateTexture(device, width, height, format, sharable: true)
            : null;

        if (published == null)
        {
            Release((nint)staging);
            Release((nint)device);
            return false;
        }

        ExportSharedHandle(published);

        _device           = device;
        _stagingTexture   = staging;
        _publishedTexture = published;
        return true;
    }

    public void Commit(ID3D11DeviceContext* deviceContext)
    {
        if (_stagingTexture == null || _publishedTexture == null) return;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_publishedTexture, (ID3D11Resource*)_stagingTexture);
    }

    private ID3D11Device* GetOwningDevice(ID3D11DeviceContext* deviceContext)
    {
        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null)
            _logger.Warning($"[shared-publish] '{_sharedName}': GetDevice returned null");
        return device;
    }

    private ID3D11Texture2D* CreateTexture(
        ID3D11Device* device, uint width, uint height, DXGI_FORMAT format, bool sharable)
    {
        var desc = new D3D11_TEXTURE2D_DESC
        {
            Width          = width,
            Height         = height,
            MipLevels      = 1,
            ArraySize      = 1,
            Format         = format,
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
            _logger.Warning(
                $"[shared-publish] '{_sharedName}': CreateTexture2D (sharable: {sharable}) failed: 0x{(uint)hr:X8}");
            return null;
        }
        return texture;
    }

    private void ExportSharedHandle(ID3D11Texture2D* texture)
    {
        if (!SharedResourceHandle.TryExport(
                (ID3D11Resource*)texture, _sharedName, out _sharedHandle, out HRESULT hr))
        {
            _logger.Warning($"[shared-publish] Sharing '{_sharedName}' failed: 0x{(uint)hr:X8}");
        }
    }

    private static void Release(nint resource)
    {
        if (resource != 0) FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
    }
}
