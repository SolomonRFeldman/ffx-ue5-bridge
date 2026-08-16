using System;
using System.IO;
using System.Reflection;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Publishes captured geometry to UE5 through a cross-process shared texture, packed straight from
// the stream-output buffer by a compute shader - see SceneGeometryPack.hlsl for the texel layout.
internal sealed unsafe class SceneGeometrySharedBuffer
{
    public const uint MaxVertices = 1048576;

    private const uint TexelsPerVertex = 2;
    private const uint TextureWidth    = 16384;
    private const uint HeaderRows      = 1;
    private const uint ComputeThreadGroupSize = 64;

    private const string SharedName = "FFX_GPU_SceneGeometry";

    private const string ShaderResourceName = "SceneGeometryPack.cso";

    private const uint SrvDimensionBufferEx = 11;
    private const uint BufferExSrvFlagRaw   = 1;
    private const uint UavDimensionTexture2D = 4;

    public static uint TextureHeight =>
        HeaderRows + (MaxVertices * TexelsPerVertex + TextureWidth - 1) / TextureWidth;

    private readonly FhLogger _logger;

    private ID3D11Texture2D* _packTexture;
    private ID3D11Texture2D* _sharedTexture;
    private nint _sharedHandle;
    private nint _unorderedAccessView;
    private nint _computeShader;
    private nint _paramsBuffer;

    private ID3D11Buffer* _srvSourceBuffer;
    private nint _sourceShaderResourceView;

    private uint _frameSerial;
    private bool _creationFailed;

    private System.Collections.Generic.IReadOnlyList<SceneDrawCapture.DrawRecord>? _pendingDraws;

    private const uint CameraTailTexels = 13;

    // Per draw: the CPU-built table entry, then its material parameters, filled by the pack shader.
    private const uint TexelsPerDraw = 3;

    // CHR_TEXTURE_ANIMATION layers live in their own table rather than inflating every draw - only
    // a few draws use them. Draws point at it through flags bits 16-23; 0 means no layers.
    // 7 bits of slot index in the flags word, so 127 slots; bit 23 carries the discard flag.
    public const uint AnimLayerCount = 6;
    private const uint MaxAnimSlots = 127;
    private const uint TexelsPerAnimSlot = 10;

    // Bot: Effect blend equations, four draws to a texel, riding in row 0's slack because the flags word
    // is full to bit 23. CPU-written only; the pack shader never touches it.
    private const uint EffectsPerTexel = 4;

    private int[]? _materialSlots;

    // Per draw: which anim table slot the draw uses, -1 for none. Both reused across frames.
    private int[]? _animSlots;
    private float[]? _animTable;
    private float[]? _effectTable;

    public const uint MaxDraws = 4096;

    private const uint AnimTableTexel = 1 + MaxDraws * TexelsPerDraw;

    private const uint EffectTableTexel = AnimTableTexel + MaxAnimSlots * TexelsPerAnimSlot;

    public SceneGeometrySharedBuffer(FhLogger logger) => _logger = logger;

    public bool EnsureCreated(ID3D11Device* device)
    {
        if (_sharedTexture != null && _computeShader != 0) return true;
        if (_creationFailed || device == null) return false;

        if (!CreateSharedTexture(device) || !CreateComputeShader(device) || !CreateParamsBuffer(device))
        {
            _creationFailed = true;
            return false;
        }

        return true;
    }

    public void Publish(
        ID3D11DeviceContext* deviceContext,
        ID3D11Buffer* streamOutBuffer,
        uint vertexCount,
        System.Collections.Generic.IReadOnlyList<SceneDrawCapture.DrawRecord> draws,
        nint cameraConstantBuffer,
        SceneMaterialColourCapture materialColours)
    {
        _pendingDraws = draws;
        if (_sharedTexture == null || _computeShader == 0 || deviceContext == null || streamOutBuffer == null) return;

        uint clampedCount = Math.Min(vertexCount, MaxVertices);
        if (clampedCount == 0) return;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return;

        try
        {
            if (!EnsureSourceShaderResourceView(device, streamOutBuffer)) return;

            _frameSerial++;
            UpdateParams(deviceContext, clampedCount, cameraConstantBuffer != 0);

            UploadMaterialSlots(deviceContext, materialColours);

            using (ComputeStageScope.Capture(deviceContext))
            {
                nint uav = _unorderedAccessView;
                uint uavInitialCount = 0;
                nint* constants = stackalloc nint[2];
                constants[0] = _paramsBuffer;
                constants[1] = cameraConstantBuffer;

                nint* views = stackalloc nint[6];
                views[0] = _sourceShaderResourceView;
                views[1] = materialColours.ShaderResourceView;
                views[2] = materialColours.SlotShaderResourceView;
                views[3] = materialColours.ScalarShaderResourceView;
                views[4] = materialColours.AnimSlotShaderResourceView;
                views[5] = materialColours.AnimShaderResourceView;

                FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShader(deviceContext).fnptr!(deviceContext, _computeShader, 0, 0);
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShaderResources(deviceContext).fnptr!(deviceContext, 0, 6, views);
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews(deviceContext)
                    .fnptr!(deviceContext, 0, 1, &uav, &uavInitialCount);
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetConstantBuffers(deviceContext).fnptr!(deviceContext, 0, 2, constants);

                uint groups = (clampedCount + ComputeThreadGroupSize - 1) / ComputeThreadGroupSize;
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_Dispatch(deviceContext).fnptr!(deviceContext, groups, 1, 1);

                // Unbind our UAV before the scope rebinds the game's: a resource cannot be bound as
                // a UAV and a copy source at the same time.
                nint nullView = 0;
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews(deviceContext)
                    .fnptr!(deviceContext, 0, 1, &nullView, &uavInitialCount);
            }

            // Vertex rows copied FIRST, header row LAST: the consumer treats a new serial as
            // "frame ready", and a single CopyResource has no defined internal order.
            uint vertexRows = (clampedCount * TexelsPerVertex + TextureWidth - 1) / TextureWidth;

            var vertexRowsBox = new D3D11_BOX
            {
                left = 0, right = TextureWidth,
                top  = HeaderRows, bottom = HeaderRows + vertexRows,
                front = 0, back = 1,
            };
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext).fnptr!(
                deviceContext,
                (ID3D11Resource*)_sharedTexture, 0, 0, HeaderRows, 0,
                (ID3D11Resource*)_packTexture, 0, &vertexRowsBox);

            var headerRowBox = new D3D11_BOX
            {
                left = 0, right = TextureWidth,
                top  = 0, bottom = HeaderRows,
                front = 0, back = 1,
            };
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext).fnptr!(
                deviceContext,
                (ID3D11Resource*)_sharedTexture, 0, 0, 0, 0,
                (ID3D11Resource*)_packTexture, 0, &headerRowBox);
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    private static void ReleaseIfSet(nint comObject)
    {
        if (comObject != 0) FfxD3D11Calls.ComRelease(comObject).fnptr!(comObject);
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
            Width          = TextureWidth,
            Height         = TextureHeight,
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
                $"[scene-share] CreateTexture2D ({purpose}) failed: 0x{(uint)hr:X8} ({TextureWidth}x{TextureHeight})");
            return null;
        }
        return texture;
    }

    private bool EnsureSourceShaderResourceView(ID3D11Device* device, ID3D11Buffer* streamOutBuffer)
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

    private void UploadMaterialSlots(ID3D11DeviceContext* deviceContext, SceneMaterialColourCapture materialColours)
    {
        int drawCount = _pendingDraws == null ? 0 : Math.Min(_pendingDraws.Count, (int)MaxDraws);
        if (drawCount == 0) return;

        if (_materialSlots == null || _materialSlots.Length < drawCount) _materialSlots = new int[drawCount];

        for (int i = 0; i < drawCount; i++) _materialSlots[i] = _pendingDraws![i].MaterialSlot;

        fixed (int* slots = _materialSlots)
        {
            materialColours.UpdateSlots(deviceContext, slots, (uint)drawCount);
        }

        // UpdateParams fills _animSlots while building row 0, so it always runs before this.
        if (_animSlots == null || _animSlots.Length < drawCount) return;

        fixed (int* slots = _animSlots)
        {
            materialColours.UpdateAnimSlots(deviceContext, slots, (uint)drawCount);
        }
    }

    private void UpdateParams(ID3D11DeviceContext* deviceContext, uint vertexCount, bool cameraPresent)
    {
        uint drawCountForShader = _pendingDraws == null ? 0 : Math.Min((uint)_pendingDraws.Count, MaxDraws);

        uint* parameters = stackalloc uint[8];
        parameters[0] = vertexCount;
        parameters[1] = TextureWidth;
        parameters[2] = CanonicalVertex.StrideBytes;
        parameters[3] = cameraPresent ? 1u : 0u;
        parameters[4] = _frameSerial;
        parameters[5] = drawCountForShader;
        parameters[6] = AnimTableTexel;
        parameters[7] = 0;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_paramsBuffer, 0, null, parameters, 32, 32);

        // Row 0 wire format: texel 0 = [vertexCount, strideBytes, frameSerial, drawCount], then two
        // texels per draw. The first is [firstVertex, vertexCount, textureId, flags], where flags is
        // bits 0-1 blend mode, bit 2 has vertex color, bits 3-9 the FfxMainShader the draw's pixel
        // shader was compiled from (0 = unknown); textureId -1 = untextured. The second carries the
        // material span slot on the way in, and the pack shader replaces it with MaterialColour.
        int drawCount = _pendingDraws == null ? 0 : Math.Min(_pendingDraws.Count, (int)MaxDraws);
        int texelCount = 1 + drawCount * (int)TexelsPerDraw;

        float[] rowZero = new float[texelCount * 4];
        rowZero[0] = vertexCount;
        rowZero[1] = CanonicalVertex.StrideBytes;
        rowZero[2] = _frameSerial;
        rowZero[3] = drawCount;

        _animTable ??= new float[MaxAnimSlots * TexelsPerAnimSlot * 4];
        _effectTable ??= new float[MaxDraws];
        if (_animSlots == null || _animSlots.Length < drawCount) _animSlots = new int[drawCount];

        float[] animTable = _animTable;
        float[] effectTable = _effectTable;
        int animSlotCount = 0;

        for (int i = 0; i < drawCount; i++)
        {
            SceneDrawCapture.DrawRecord draw = _pendingDraws![i];
            int texel = (1 + i * (int)TexelsPerDraw) * 4;

            int animSlot = -1;
            if (draw.AnimTextureIds != null && animSlotCount < MaxAnimSlots)
            {
                animSlot = animSlotCount++;

                // Texels 0-1 are the layer texture ids; the pack shader fills 2-9 from cb0.
                int animTexel = animSlot * (int)TexelsPerAnimSlot * 4;
                for (int layer = 0; layer < AnimLayerCount; layer++)
                    animTable[animTexel + layer] = draw.AnimTextureIds[layer];
            }
            _animSlots[i] = animSlot;

            int flags = (int)draw.BlendMode | (draw.HasColor ? 4 : 0) | ((int)draw.MainShader << 3)
                      | (draw.HasAlphaThreshold ? 1 << 10 : 0)
                      | ((draw.AlphaThresholdComponent & 3) << 11)
                      | (draw.AlphaBlending ? 1 << 13 : 0)
                      // Bit 14 is retired (was ALPHA_ENABLED); reusing it would let a stale mod
                      // read as two-sided.
                      | (draw.DoubleSided ? 1 << 15 : 0)
                      | (((animSlot + 1) & 0x7F) << 16)
                      | (draw.Discards ? 1 << 23 : 0);

            rowZero[texel + 0] = draw.FirstVertex;
            rowZero[texel + 1] = draw.VertexCount;
            rowZero[texel + 2] = draw.TextureId;
            rowZero[texel + 3] = flags;

            rowZero[texel + 4] = draw.MaterialSlot;

            // Bot: Blend bits 0-2, shading model 3-8, screen-space 9, soft-particle present 10.
            effectTable[i] = (int)draw.Effect.Blend
                           | ((int)draw.Effect.Variant << 3)
                           | (draw.Effect.IsScreenSpace ? 1 << 9 : 0)
                           | (draw.HasSoftParticle ? 1 << 10 : 0);
        }

        UploadRowZeroRegion(deviceContext, 0, texelCount, rowZero);

        if (animSlotCount > 0)
        {
            UploadRowZeroRegion(
                deviceContext, (int)AnimTableTexel, animSlotCount * (int)TexelsPerAnimSlot, animTable);
        }

        // Bot: Whole texels only, so the tail rounds up over draws that do not exist; the consumer stops
        // at drawCount and never reads them.
        int effectTexels = (drawCount + (int)EffectsPerTexel - 1) / (int)EffectsPerTexel;
        if (effectTexels > 0)
        {
            UploadRowZeroRegion(deviceContext, (int)EffectTableTexel, effectTexels, effectTable);
        }
    }

    private void UploadRowZeroRegion(
        ID3D11DeviceContext* deviceContext, int firstTexel, int texelCount, float[] texels)
    {
        var box = new D3D11_BOX
        {
            left = (uint)firstTexel, right = (uint)(firstTexel + texelCount),
            top  = 0, bottom = 1,
            front = 0, back = 1,
        };

        uint bytes = (uint)texelCount * 16;
        fixed (float* pointer = texels)
        {
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
                .fnptr!(deviceContext, (ID3D11Resource*)_packTexture, 0, &box, pointer, bytes, bytes);
        }
    }

    private bool ExportSharedHandle(ID3D11Resource* resource)
    {
        if (SharedResourceHandle.TryExport(resource, SharedName, out _sharedHandle, out HRESULT hr)) return true;

        _logger.Warning($"[scene-share] Sharing '{SharedName}' failed: 0x{(uint)hr:X8}");
        return false;
    }
}
