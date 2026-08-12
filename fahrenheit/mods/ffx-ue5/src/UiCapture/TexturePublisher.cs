using System.IO.MemoryMappedFiles;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Publishes frames to UE5 through shared textures named '<shared name><index>', with the index of
// the finished buffer in '<shared name>Index'.
internal sealed unsafe class TexturePublisher
{
    public const int BufferCount = 2;

    private const int MmfSize      = 64;
    private const int OffsetIndex  = 0;

    private readonly FhLogger _logger;
    private readonly string _sharedName;
    private readonly SharedMemoryChannel _indexChannel = new();

    private ID3D11Device* _device;
    private readonly ID3D11Texture2D*[] _textures = new ID3D11Texture2D*[BufferCount];

    private uint _writeIndex;

    public TexturePublisher(FhLogger logger, string sharedName)
    {
        _logger     = logger;
        _sharedName = sharedName;
    }

    public ID3D11Device* Device     => _device;
    public uint          WriteIndex => _writeIndex;

    public ID3D11Texture2D* Texture(uint index) => _textures[index];

    public bool EnsureCreated(
        ID3D11DeviceContext* deviceContext, uint width, uint height, DXGI_FORMAT format)
    {
        if (_textures[0] != null) return true;

        ID3D11Device* device = GetOwningDevice(deviceContext);
        if (device == null) return false;

        for (uint buffer = 0; buffer < BufferCount; buffer++)
        {
            ID3D11Texture2D* texture = CreateTexture(device, width, height, format);
            if (texture == null)
            {
                ReleaseTextures();
                Release((nint)device);
                return false;
            }

            _textures[buffer] = texture;
            ExportSharedHandle(buffer);
        }

        _indexChannel.Open($"{_sharedName}Index", MmfSize, MemoryMappedFileAccess.ReadWrite, _logger);

        _device = device;
        return true;
    }

    public void Commit()
    {
        if (_textures[0] == null) return;

        _indexChannel.WriteUInt32(OffsetIndex, _writeIndex);
        _writeIndex = (_writeIndex + 1) % BufferCount;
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
        ID3D11Device* device, uint width, uint height, DXGI_FORMAT format)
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
            MiscFlags      = D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED
                | D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED_NTHANDLE,
        };

        ID3D11Texture2D* texture = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D(device).fnptr!(device, &desc, null, &texture);
        if (hr != HRESULT.S_OK || texture == null)
        {
            _logger.Warning($"[shared-publish] '{_sharedName}': CreateTexture2D failed: 0x{(uint)hr:X8}");
            return null;
        }
        return texture;
    }

    private void ExportSharedHandle(uint buffer)
    {
        string name = $"{_sharedName}{buffer}";

        if (!SharedResourceHandle.TryExport(
                (ID3D11Resource*)_textures[buffer], name, out _, out HRESULT hr))
        {
            _logger.Warning($"[shared-publish] Sharing '{name}' failed: 0x{(uint)hr:X8}");
        }
    }

    private void ReleaseTextures()
    {
        for (uint buffer = 0; buffer < BufferCount; buffer++)
        {
            Release((nint)_textures[buffer]);
            _textures[buffer] = null;
        }
    }

    private static void Release(nint resource)
    {
        if (resource != 0) FfxD3D11Calls.ComRelease(resource).fnptr!(resource);
    }
}
