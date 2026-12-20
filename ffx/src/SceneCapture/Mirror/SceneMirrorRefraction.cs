using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: What FFX's refraction water reads as the scene behind it while the mirror replays it. FFX's own copy of its frame
// holds everything FFX drew, replaced draws included, and never UE5's world. The replay reads the mirror's own scene as
// it stood at the frame's first water draw instead, or a plain black or white: the water mixes its own colour with what
// lies behind by how much of that shows through, so the two leave its colour and, by their difference, that amount.
internal sealed unsafe class SceneMirrorRefraction
{
    private const uint Black = 0x00000000;
    private const uint White = 0xFFFFFFFF;

    private readonly FhLogger _logger;

    private ID3D11Texture2D* _sceneCopy;
    private nint _sceneCopyView;
    private ID3D11Texture2D* _black;
    private nint _blackView;
    private ID3D11Texture2D* _white;
    private nint _whiteView;
    private uint _width;
    private uint _height;
    private uint _copiedFrameId;
    private bool _copied;

    public SceneMirrorRefraction(FhLogger logger) => _logger = logger;

    public nint SceneView => _sceneCopyView;
    public nint BlackView => _blackView;
    public nint WhiteView => _whiteView;

    // Bot: Sized to the mirror's scene, which the copy is taken from.
    public bool EnsureCreated(ID3D11DeviceContext* deviceContext, ID3D11Device* device, uint width, uint height)
    {
        if (_black == null && !TryCreateConstant(deviceContext, device, "refraction black", Black, out _black, out _blackView))
            return false;
        if (_white == null && !TryCreateConstant(deviceContext, device, "refraction white", White, out _white, out _whiteView))
            return false;
        if (_sceneCopy != null && width == _width && height == _height) return true;

        ReleaseSceneCopy();
        if (!TryCreateView(device, "refraction scene", width, height, out _sceneCopy, out _sceneCopyView)) return false;

        _width  = width;
        _height = height;
        _copied = false;
        return true;
    }

    // Bot: Once a frame, as FFX copies its own frame once before its water draws.
    public void CopyScene(ID3D11DeviceContext* deviceContext, uint frameId, ID3D11Resource* sceneColour)
    {
        if (_copied && _copiedFrameId == frameId) return;
        _copied        = true;
        _copiedFrameId = frameId;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopyResource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_sceneCopy, sceneColour);
    }

    private bool TryCreateConstant(
        ID3D11DeviceContext* deviceContext, ID3D11Device* device, string name, uint colour,
        out ID3D11Texture2D* texture, out nint view)
    {
        if (!TryCreateView(device, name, 1, 1, out texture, out view)) return false;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)texture, 0, null, &colour, sizeof(uint), 0);
        return true;
    }

    private bool TryCreateView(
        ID3D11Device* device, string name, uint width, uint height, out ID3D11Texture2D* texture, out nint view)
    {
        view    = 0;
        texture = GpuTexture.Create(
            _logger, device, name, width, height, DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM,
            D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE, shared: false);
        if (texture == null) return false;

        nint created = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateShaderResourceView(device)
            .fnptr!(device, (ID3D11Resource*)texture, null, &created);
        if (hr != HRESULT.S_OK || created == 0)
        {
            _logger.Warning($"[scene-mirror] '{name}' CreateShaderResourceView failed: 0x{(uint)hr:X8}");
            GpuTexture.Release((nint)texture);
            texture = null;
            return false;
        }

        view = created;
        return true;
    }

    private void ReleaseSceneCopy()
    {
        GpuTexture.Release(_sceneCopyView);
        GpuTexture.Release((nint)_sceneCopy);
        _sceneCopyView = 0;
        _sceneCopy     = null;
    }
}
