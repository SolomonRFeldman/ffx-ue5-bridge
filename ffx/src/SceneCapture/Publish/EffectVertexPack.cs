using System.IO;
using System.Reflection;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Packs a frame's captured vertices from the stream-output buffer into the texture UE5 draws them from, on the GPU
// (EffectFramePack.hlsl).
internal sealed unsafe class EffectVertexPack
{
    private const string ShaderResourceName = "EffectFramePack.cso";

    private const uint SrvDimensionBufferEx   = 11;
    private const uint BufferExSrvFlagRaw     = 1;
    private const uint UavDimensionTexture2D  = 4;
    private const uint ComputeThreadGroupSize = 64;
    private const uint ParamsBytes            = 16;

    private readonly FhLogger _logger;

    private nint _computeShader;
    private nint _paramsBuffer;
    private nint _streamOutView;
    private bool _creationFailed;

    public EffectVertexPack(FhLogger logger) => _logger = logger;

    public bool EnsureCreated(ID3D11Device* device, ID3D11Buffer* streamOut)
    {
        if (_streamOutView != 0) return true;
        if (_creationFailed) return false;

        _creationFailed = !CreateComputeShader(device) || !CreateParamsBuffer(device) || !CreateStreamOutView(device, streamOut);
        return !_creationFailed;
    }

    // Bot: The view Pack writes texture through, released by the caller; 0 when it can't be made.
    public nint CreateWriteView(ID3D11Device* device, ID3D11Resource* texture)
    {
        var desc = new FfxD3D11Calls.FfxTexture2DUavDesc
        {
            Format        = DXGI_FORMAT.DXGI_FORMAT_R32G32B32A32_FLOAT,
            ViewDimension = UavDimensionTexture2D,
            MipSlice      = 0,
        };

        nint created = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateUnorderedAccessView(device).fnptr!(device, texture, &desc, &created);
        if (hr != HRESULT.S_OK || created == 0)
        {
            _logger.Warning($"[effect-vertices] CreateUnorderedAccessView failed: 0x{(uint)hr:X8}");
            return 0;
        }
        return created;
    }

    public void Pack(ID3D11DeviceContext* deviceContext, uint vertexCount, nint writeView, uint textureWidth)
    {
        uint* parameters = stackalloc uint[4] { vertexCount, textureWidth, CanonicalVertex.StrideBytes, 0 };
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_paramsBuffer, 0, null, parameters, ParamsBytes, ParamsBytes);

        using (ComputeStageScope.Capture(deviceContext))
        {
            uint initialCount = 0;
            nint constants    = _paramsBuffer;
            nint source       = _streamOutView;

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShader(deviceContext).fnptr!(deviceContext, _computeShader, 0, 0);
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShaderResources(deviceContext).fnptr!(deviceContext, 0, 1, &source);
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews(deviceContext)
                .fnptr!(deviceContext, 0, 1, &writeView, &initialCount);
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetConstantBuffers(deviceContext).fnptr!(deviceContext, 0, 1, &constants);

            uint groups = (vertexCount + ComputeThreadGroupSize - 1) / ComputeThreadGroupSize;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_Dispatch(deviceContext).fnptr!(deviceContext, groups, 1, 1);
        }
    }

    private bool CreateStreamOutView(ID3D11Device* device, ID3D11Buffer* streamOut)
    {
        D3D11_BUFFER_DESC bufferDesc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(streamOut).fnptr!(streamOut, &bufferDesc);

        var desc = new FfxD3D11Calls.FfxBufferSrvDesc
        {
            Format        = DXGI_FORMAT.DXGI_FORMAT_R32_TYPELESS, // Bot: required for a raw view
            ViewDimension = SrvDimensionBufferEx,
            FirstElement  = 0,
            NumElements   = bufferDesc.ByteWidth / 4,
            Flags         = BufferExSrvFlagRaw,
        };

        nint view = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateShaderResourceView(device)
            .fnptr!(device, (ID3D11Resource*)streamOut, &desc, &view);
        if (hr != HRESULT.S_OK || view == 0)
        {
            _logger.Warning($"[effect-vertices] Raw SRV over the stream-output buffer failed: 0x{(uint)hr:X8}");
            return false;
        }

        _streamOutView = view;
        return true;
    }

    private bool CreateComputeShader(ID3D11Device* device)
    {
        byte[]? bytecode = LoadEmbeddedShader();
        if (bytecode == null) return false;

        nint shader = 0;
        fixed (byte* bytecodePtr = bytecode)
        {
            HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateComputeShader(device)
                .fnptr!(device, bytecodePtr, (nuint)bytecode.Length, 0, &shader);
            if (hr != HRESULT.S_OK || shader == 0)
            {
                _logger.Warning($"[effect-vertices] CreateComputeShader failed: 0x{(uint)hr:X8}");
                return false;
            }
        }

        _computeShader = shader;
        return true;
    }

    private byte[]? LoadEmbeddedShader()
    {
        using Stream? stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(ShaderResourceName);
        if (stream == null)
        {
            _logger.Warning($"[effect-vertices] Embedded shader '{ShaderResourceName}' is missing from the assembly");
            return null;
        }

        using var memory = new MemoryStream();
        stream.CopyTo(memory);
        return memory.ToArray();
    }

    private bool CreateParamsBuffer(ID3D11Device* device)
    {
        var desc = new D3D11_BUFFER_DESC
        {
            ByteWidth      = ParamsBytes,
            Usage          = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags      = D3D11_BIND_FLAG.D3D11_BIND_CONSTANT_BUFFER,
            CPUAccessFlags = 0,
            MiscFlags      = 0,
        };

        ID3D11Buffer* buffer = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device).fnptr!(device, &desc, null, &buffer);
        if (hr != HRESULT.S_OK || buffer == null)
        {
            _logger.Warning($"[effect-vertices] Pack parameter buffer creation failed: 0x{(uint)hr:X8}");
            return false;
        }

        _paramsBuffer = (nint)buffer;
        return true;
    }
}
