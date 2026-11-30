using System.IO;
using System.Reflection;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Owns the D3D objects behind the cross-process share: the pack target the compute shader
// writes, the shared texture UE5 opens, and the shader/views/params that connect them.
internal sealed unsafe class SceneShareResources
{
    private const string ShaderResourceName = "EffectFramePack.cso";

    private static readonly string SharedName = $"FFX_GPU_EffectFrame_{FfxSession.Id}";

    private const uint SrvDimensionBufferEx  = 11;
    private const uint BufferExSrvFlagRaw    = 1;
    private const uint UavDimensionTexture2D = 4;

    private readonly FhLogger _logger;

    private ID3D11Texture2D* _packTexture;
    private ID3D11Texture2D* _sharedTexture;
    private nint _sharedHandle;
    private nint _unorderedAccessView;
    private nint _computeShader;
    private nint _paramsBuffer;

    private ID3D11Buffer* _srvSourceBuffer;
    private nint _sourceShaderResourceView;

    private bool _creationFailed;

    public SceneShareResources(FhLogger logger) => _logger = logger;

    public ID3D11Texture2D* PackTexture   => _packTexture;
    public ID3D11Texture2D* SharedTexture => _sharedTexture;
    public nint UnorderedAccessView       => _unorderedAccessView;
    public nint ComputeShader             => _computeShader;
    public nint ParamsBuffer              => _paramsBuffer;
    public nint SourceShaderResourceView  => _sourceShaderResourceView;

    public bool IsCreated => _sharedTexture != null && _computeShader != 0;

    public bool EnsureCreated(ID3D11Device* device)
    {
        if (IsCreated) return true;
        if (_creationFailed || device == null) return false;

        if (!CreateSharedTexture(device) || !CreateComputeShader(device) || !CreateParamsBuffer(device))
        {
            _creationFailed = true;
            return false;
        }

        return true;
    }

    public bool EnsureSourceShaderResourceView(ID3D11Device* device, ID3D11Buffer* streamOutBuffer)
    {
        if (_sourceShaderResourceView != 0 && _srvSourceBuffer == streamOutBuffer) return true;

        if (_sourceShaderResourceView != 0)
        {
            FfxD3D11Calls.ComRelease(_sourceShaderResourceView).fnptr!(_sourceShaderResourceView);
            _sourceShaderResourceView = 0;
        }

        D3D11_BUFFER_DESC bufferDesc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(streamOutBuffer).fnptr!(streamOutBuffer, &bufferDesc);

        var srvDesc = new FfxD3D11Calls.FfxBufferSrvDesc
        {
            Format        = DXGI_FORMAT.DXGI_FORMAT_R32_TYPELESS, // required for a raw view
            ViewDimension = SrvDimensionBufferEx,
            FirstElement  = 0,
            NumElements   = bufferDesc.ByteWidth / 4,
            Flags         = BufferExSrvFlagRaw,
        };

        nint srv = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateShaderResourceView(device)
            .fnptr!(device, (ID3D11Resource*)streamOutBuffer, &srvDesc, &srv);
        if (hr != HRESULT.S_OK || srv == 0)
        {
            _logger.Warning($"[scene-share] Raw SRV over the stream-output buffer failed: 0x{(uint)hr:X8}");
            return false;
        }

        _sourceShaderResourceView = srv;
        _srvSourceBuffer = streamOutBuffer;
        return true;
    }

    private bool CreateSharedTexture(ID3D11Device* device)
    {
        _packTexture = CreateTexture(
            device,
            D3D11_BIND_FLAG.D3D11_BIND_UNORDERED_ACCESS,
            0,
            "compute pack target");
        if (_packTexture == null) return false;

        _sharedTexture = CreateTexture(
            device,
            D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE,
            D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED
            | D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED_NTHANDLE,
            "shared publish target");
        if (_sharedTexture == null) return false;

        var uavDesc = new FfxD3D11Calls.FfxTexture2DUavDesc
        {
            Format        = DXGI_FORMAT.DXGI_FORMAT_R32G32B32A32_FLOAT,
            ViewDimension = UavDimensionTexture2D,
            MipSlice      = 0,
        };

        nint uav = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateUnorderedAccessView(device)
            .fnptr!(device, (ID3D11Resource*)_packTexture, &uavDesc, &uav);
        if (hr != HRESULT.S_OK || uav == 0)
        {
            _logger.Warning($"[scene-share] CreateUnorderedAccessView failed: 0x{(uint)hr:X8}");
            return false;
        }
        _unorderedAccessView = uav;

        return ExportSharedHandle((ID3D11Resource*)_sharedTexture);
    }

    private ID3D11Texture2D* CreateTexture(
        ID3D11Device* device, D3D11_BIND_FLAG bindFlags, D3D11_RESOURCE_MISC_FLAG miscFlags, string purpose)
    {
        var desc = new D3D11_TEXTURE2D_DESC
        {
            Width          = EffectFrameSharedBuffer.TextureWidth,
            Height         = EffectFrameSharedBuffer.TextureHeight,
            MipLevels      = 1,
            ArraySize      = 1,
            Format         = DXGI_FORMAT.DXGI_FORMAT_R32G32B32A32_FLOAT,
            SampleDesc     = new DXGI_SAMPLE_DESC { Count = 1, Quality = 0 },
            Usage          = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags      = bindFlags,
            CPUAccessFlags = 0,
            MiscFlags      = miscFlags,
        };

        ID3D11Texture2D* texture = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D(device).fnptr!(device, &desc, null, &texture);
        if (hr != HRESULT.S_OK || texture == null)
        {
            _logger.Warning(
                $"[scene-share] CreateTexture2D ({purpose}) failed: 0x{(uint)hr:X8} " +
                $"({EffectFrameSharedBuffer.TextureWidth}x{EffectFrameSharedBuffer.TextureHeight})");
            return null;
        }
        return texture;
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
                _logger.Warning($"[scene-share] CreateComputeShader failed: 0x{(uint)hr:X8}");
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
            _logger.Warning($"[scene-share] Embedded shader '{ShaderResourceName}' is missing from the assembly");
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
            ByteWidth      = 32,
            Usage          = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags      = D3D11_BIND_FLAG.D3D11_BIND_CONSTANT_BUFFER,
            CPUAccessFlags = 0,
            MiscFlags      = 0,
        };

        ID3D11Buffer* buffer = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device).fnptr!(device, &desc, null, &buffer);
        if (hr != HRESULT.S_OK || buffer == null)
        {
            _logger.Warning($"[scene-share] Pack parameter buffer creation failed: 0x{(uint)hr:X8}");
            return false;
        }

        _paramsBuffer = (nint)buffer;
        return true;
    }

    private bool ExportSharedHandle(ID3D11Resource* resource)
    {
        if (SharedResourceHandle.TryExport(resource, SharedName, out _sharedHandle, out HRESULT hr)) return true;

        _logger.Warning($"[scene-share] Sharing '{SharedName}' failed: 0x{(uint)hr:X8}");
        return false;
    }
}
