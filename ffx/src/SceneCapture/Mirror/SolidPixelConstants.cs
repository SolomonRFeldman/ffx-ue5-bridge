using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Makes a blended draw keep only its solid pixels: FFX's shader discards pixels whose alpha is below its
// AlphaThreshold, so the draw is issued with a copy of its constants whose threshold is SolidAlpha.
internal sealed unsafe class SolidPixelConstants
{
    private const float SolidAlpha = 0.5f;

    // Bot: The most a D3D11 constant buffer that ConstantBufferShadow keeps a copy of can hold.
    private const int MaxBytes = 8192;

    private readonly FhLogger _logger;
    private readonly PipelineStateShadow _pipeline;
    private readonly BoundPixelConstants _constants;
    private readonly SceneMaterialParameters _parameters;

    private ID3D11Buffer* _buffer;
    private nint _gameBuffer;

    public SolidPixelConstants(
        FhLogger logger, PipelineStateShadow pipeline, BoundPixelConstants constants, SceneMaterialParameters parameters)
    {
        _logger     = logger;
        _pipeline   = pipeline;
        _constants  = constants;
        _parameters = parameters;
    }

    // Bot: False, with nothing bound, for a draw whose solid pixels can't be told apart, or that has none because its
    // whole material is faded. FFX's room shader tests only its texture's alpha, so a strip blending one ground into
    // another by its vertices' alpha counts as solid throughout.
    public bool TryBind(ID3D11DeviceContext* deviceContext, ID3D11Device* device, nint pixelShader)
    {
        if (!_parameters.TryGetDiscardThresholdOffset(pixelShader, out uint thresholdOffset)) return false;
        if (!_constants.TryOpen(out PixelConstants constants)) return false;
        if (_parameters.TryGetMaterialColourOffset(pixelShader, out uint colourOffset)
            && constants.TryRead(colourOffset + 3 * sizeof(float), out float materialAlpha)
            && materialAlpha < SolidAlpha) return false;

        nint gameBuffer = _pipeline.PixelConstantBuffer;
        uint bytes = ByteWidthOf(gameBuffer);
        if (bytes > MaxBytes || thresholdOffset + sizeof(float) > bytes) return false;

        byte* contents = stackalloc byte[MaxBytes];
        if (!constants.TryRead(0, bytes, contents)) return false;
        if (!EnsureBuffer(device)) return false;

        *(float*)(contents + thresholdOffset) = SolidAlpha;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_buffer, 0, null, contents, 0, 0);

        _gameBuffer = gameBuffer;
        Bind(deviceContext, (nint)_buffer);
        return true;
    }

    public void Restore(ID3D11DeviceContext* deviceContext) => Bind(deviceContext, _gameBuffer);

    private static void Bind(ID3D11DeviceContext* deviceContext, nint buffer) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetConstantBuffers(deviceContext).fnptr!(deviceContext, 0, 1, &buffer);

    private static uint ByteWidthOf(nint buffer)
    {
        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc((ID3D11Buffer*)buffer).fnptr!((ID3D11Buffer*)buffer, &desc);
        return desc.ByteWidth;
    }

    private bool EnsureBuffer(ID3D11Device* device)
    {
        if (_buffer != null) return true;

        var desc = new D3D11_BUFFER_DESC
        {
            ByteWidth = MaxBytes,
            Usage     = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags = D3D11_BIND_FLAG.D3D11_BIND_CONSTANT_BUFFER,
        };
        ID3D11Buffer* created = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device).fnptr!(device, &desc, null, &created);
        if (hr != HRESULT.S_OK || created == null)
        {
            _logger.Warning($"[scene-mirror] could not make the solid pixel constants: 0x{(uint)hr:X8}");
            return false;
        }

        _buffer = created;
        return true;
    }
}
