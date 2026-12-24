using System.IO;
using System.Reflection;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Tells a blended draw's solid pixels from its faded ones by the alpha FFX's own shader gives them. The draw is
// issued into AlphaView first, then again while keeping solid, whose pixel shader discards what isn't solid.
internal sealed unsafe class SolidPixels
{
    private const string ShaderResourceName = "SolidPixels.cso";

    private const uint AlphaSlot = 0;
    private const uint DepthSlot = 1;

    private readonly FhLogger _logger;

    private void* _pixelShader;
    private bool _shaderFailed;
    private ID3D11Texture2D* _alpha;
    private ID3D11RenderTargetView* _alphaTarget;
    private nint _alphaTexture;
    private uint _width;
    private uint _height;
    private nint _gameAlphaSlot;
    private nint _gameDepthSlot;

    public SolidPixels(FhLogger logger) => _logger = logger;

    public ID3D11RenderTargetView* AlphaView => _alphaTarget;

    public bool EnsureCreated(ID3D11Device* device, uint width, uint height)
    {
        if (_shaderFailed) return false;
        if (_pixelShader == null && !TryCreateShader(device))
        {
            _shaderFailed = true;
            return false;
        }
        if (_alpha != null && width == _width && height == _height) return true;

        ReleaseAlpha();
        if (!TryCreateAlpha(device, width, height))
        {
            ReleaseAlpha();
            return false;
        }
        _width  = width;
        _height = height;
        return true;
    }

    public void ClearAlpha(ID3D11DeviceContext* deviceContext)
    {
        float* nothingDrawn = stackalloc float[4] { 0.0f, 0.0f, 0.0f, 0.0f };
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView(deviceContext)
            .fnptr!(deviceContext, _alphaTarget, nothingDrawn);
    }

    public void BeginKeepingSolid(ID3D11DeviceContext* deviceContext, nint drawnDepth)
    {
        _gameAlphaSlot = PixelTextureSlot.Take(deviceContext, AlphaSlot);
        _gameDepthSlot = PixelTextureSlot.Take(deviceContext, DepthSlot);
        PixelTextureSlot.Set(deviceContext, AlphaSlot, _alphaTexture);
        PixelTextureSlot.Set(deviceContext, DepthSlot, drawnDepth);
        SetPixelShader(deviceContext, _pixelShader);
    }

    public void EndKeepingSolid(ID3D11DeviceContext* deviceContext, nint gamePixelShader)
    {
        SetPixelShader(deviceContext, (void*)gamePixelShader);
        PixelTextureSlot.Restore(deviceContext, AlphaSlot, _gameAlphaSlot);
        PixelTextureSlot.Restore(deviceContext, DepthSlot, _gameDepthSlot);
    }

    private static void SetPixelShader(ID3D11DeviceContext* deviceContext, void* pixelShader) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetShader(deviceContext).fnptr!(deviceContext, pixelShader, 0, 0);

    private bool TryCreateAlpha(ID3D11Device* device, uint width, uint height)
    {
        _alpha = GpuTexture.Create(
            _logger, device, "drawn alpha", width, height, DXGI_FORMAT.DXGI_FORMAT_B8G8R8A8_UNORM,
            D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE, shared: false);
        if (_alpha == null) return false;

        ID3D11RenderTargetView* target = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateRenderTargetView(device)
            .fnptr!(device, (ID3D11Resource*)_alpha, null, &target);
        _alphaTarget = target;
        if (hr == HRESULT.S_OK)
        {
            nint texture = 0;
            hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateShaderResourceView(device)
                .fnptr!(device, (ID3D11Resource*)_alpha, null, &texture);
            _alphaTexture = texture;
        }
        if (hr == HRESULT.S_OK) return true;

        _logger.Warning($"[scene-mirror] could not make the drawn alpha's views: 0x{(uint)hr:X8}");
        return false;
    }

    private bool TryCreateShader(ID3D11Device* device)
    {
        using Stream? resource = Assembly.GetExecutingAssembly().GetManifestResourceStream(ShaderResourceName);
        if (resource == null)
        {
            _logger.Warning($"[scene-mirror] embedded shader '{ShaderResourceName}' is missing from the assembly");
            return false;
        }
        byte[] bytecode = new byte[resource.Length];
        resource.ReadExactly(bytecode);

        void* created = null;
        HRESULT hr;
        fixed (byte* code = bytecode)
        {
            hr = FfxD3D11Calls.D3D11_ID3D11Device_CreatePixelShader(device)
                .fnptr!(device, code, (nuint)bytecode.Length, 0, &created);
        }
        _pixelShader = created;
        if (hr == HRESULT.S_OK && created != null) return true;

        _logger.Warning($"[scene-mirror] could not make the solid pixel shader: 0x{(uint)hr:X8}");
        return false;
    }

    private void ReleaseAlpha()
    {
        GpuTexture.Release(_alphaTexture);
        GpuTexture.Release((nint)_alphaTarget);
        GpuTexture.Release((nint)_alpha);
        _alphaTexture = 0;
        _alphaTarget  = null;
        _alpha        = null;
    }
}
