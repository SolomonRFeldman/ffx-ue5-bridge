using System;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Owns the capture-side D3D buffers: the stream-output target every draw appends into, and the
// zero source used to pre-fill effect regions.
internal sealed unsafe class SceneCaptureBuffers
{
    private static uint StreamOutBufferBytes =>
        EffectFrameSharedBuffer.MaxVertices * CanonicalVertex.StrideBytes;

    private const uint ZeroBufferBytes = 1 << 20;

    private readonly FhLogger _logger;

    private ID3D11Buffer* _streamOutBuffer;
    private ID3D11Buffer* _zeroBuffer;

    private uint _zeroedThrough;

    public SceneCaptureBuffers(FhLogger logger) => _logger = logger;

    public ID3D11Buffer* StreamOut => _streamOutBuffer;

    public bool EnsureStreamOutBuffer(ID3D11Device* device)
    {
        if (_streamOutBuffer != null) return true;

        _streamOutBuffer = CreateBuffer(device, StreamOutBufferBytes, D3D11_USAGE.D3D11_USAGE_DEFAULT,
                                        D3D11_BIND_FLAG.D3D11_BIND_STREAM_OUTPUT
                                        | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE, 0,
                                        D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS);
        if (_streamOutBuffer != null) return true;

        _logger.Warning($"[scene-capture] Failed to create the {StreamOutBufferBytes / (1024 * 1024)}MB stream-output buffer");
        return false;
    }

    public bool EnsureZeroBuffer(ID3D11Device* device)
    {
        if (_zeroBuffer != null) return true;

        byte[] zeros = new byte[ZeroBufferBytes];
        fixed (byte* zerosPtr = zeros)
        {
            var data = new D3D11_SUBRESOURCE_DATA { pSysMem = zerosPtr };
            var desc = new D3D11_BUFFER_DESC
            {
                ByteWidth = ZeroBufferBytes,
                Usage     = D3D11_USAGE.D3D11_USAGE_DEFAULT,
                BindFlags = D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE,
            };

            ID3D11Buffer* buffer = null;
            FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device).fnptr!(device, &desc, &data, &buffer);
            _zeroBuffer = buffer;
        }

        if (_zeroBuffer == null)
            _logger.Warning("[scene-capture] Failed to create the zero-fill buffer");

        return _zeroBuffer != null;
    }

    public void BeginFrame() => _zeroedThrough = 0;

    public void ZeroFillStreamRegion(ID3D11DeviceContext* deviceContext, uint byteOffset, uint byteCount)
    {
        uint required = byteOffset + byteCount;
        if (required <= _zeroedThrough) return;

        uint from = Math.Max(byteOffset, _zeroedThrough);

        for (uint written = from; written < required; written += ZeroBufferBytes)
        {
            uint chunk = Math.Min(ZeroBufferBytes, StreamOutBufferBytes - written);
            if (chunk == 0) break;

            var box = new D3D11_BOX { left = 0, right = chunk, top = 0, bottom = 1, front = 0, back = 1 };

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext).fnptr!(
                deviceContext,
                (ID3D11Resource*)_streamOutBuffer, 0, written, 0, 0,
                (ID3D11Resource*)_zeroBuffer, 0, &box);

            _zeroedThrough = written + chunk;
        }
    }

    private static ID3D11Buffer* CreateBuffer(
        ID3D11Device* device, uint byteWidth, D3D11_USAGE usage,
        D3D11_BIND_FLAG bindFlags, D3D11_CPU_ACCESS_FLAG cpuAccess,
        D3D11_RESOURCE_MISC_FLAG miscFlags = 0)
    {
        var desc = new D3D11_BUFFER_DESC
        {
            ByteWidth      = byteWidth,
            Usage          = usage,
            BindFlags      = bindFlags,
            CPUAccessFlags = cpuAccess,
            MiscFlags      = miscFlags,
        };
        ID3D11Buffer* buffer = null;
        FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device).fnptr!(device, &desc, null, &buffer);
        return buffer;
    }
}
