using System;
using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Publishes captured geometry to UE5 through a cross-process shared texture, packed straight from
// the stream-output buffer by a compute shader - see SceneGeometryPack.hlsl for the texel layout.
internal sealed unsafe class SceneGeometrySharedBuffer
{
    public const uint MaxVertices = 1048576;

    // Bot: The top of the vertex space belongs to static geometry, written once per scene; the consumer
    // reads it with the same arithmetic.
    public const uint MaxStaticVertices = 262144;
    public const uint StaticVertexBase  = MaxVertices - MaxStaticVertices;

    public const uint AnimLayerCount = 6;
    public const uint MaxDraws = 4096;

    public const uint TextureWidth = 16384;

    private const uint TexelsPerVertex = 2;
    private const uint HeaderRows      = 1;
    private const uint ComputeThreadGroupSize = 64;

    public static uint TextureHeight =>
        HeaderRows + (MaxVertices * TexelsPerVertex + TextureWidth - 1) / TextureWidth;

    private readonly SceneShareResources _resources;
    private readonly SceneDrawTableEncoder _encoder = new();

    private uint _frameSerial;

    public SceneGeometrySharedBuffer(FhLogger logger) => _resources = new SceneShareResources(logger);

    public int SceneGeneration { private get; set; } = 1;

    public BackdropDepth BackdropDepth { private get; set; }

    public bool EnsureCreated(ID3D11Device* device) => _resources.EnsureCreated(device);

    public void Publish(
        ID3D11DeviceContext* deviceContext,
        ID3D11Buffer* streamOutBuffer,
        uint vertexCount,
        IReadOnlyList<SceneDrawRecord> draws,
        nint cameraConstantBuffer,
        SceneMaterialColourCapture materialColours)
    {
        if (!_resources.IsCreated || deviceContext == null || streamOutBuffer == null) return;

        uint clampedCount = Math.Min(vertexCount, MaxVertices);

        // Bot: A settled frame can have draws but no vertices of its own; the table still goes out.
        if (clampedCount == 0 && draws.Count == 0) return;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return;

        try
        {
            if (!_resources.EnsureSourceShaderResourceView(device, streamOutBuffer)) return;

            _frameSerial++;
            uint drawCount = Math.Min((uint)draws.Count, MaxDraws);
            UpdateParams(deviceContext, clampedCount, drawCount, cameraConstantBuffer != 0, firstVertex: 0);

            _encoder.EncodeRowZero(
                deviceContext, _resources.PackTexture, draws, clampedCount, _frameSerial, SceneGeneration,
                BackdropDepth);
            _encoder.UploadMaterialSlots(deviceContext, materialColours, draws);

            // Bot: Enough threads for the draw table and the camera thread even when the frame has no
            // vertices of its own - a settled frame still updates materials and camera.
            uint threadCount = Math.Max(clampedCount, Math.Max(drawCount, cameraConstantBuffer != 0 ? 1u : 0u));
            DispatchPack(deviceContext, materialColours, cameraConstantBuffer, threadCount);

            // Vertex rows copied FIRST, header row LAST: the consumer treats a new serial as
            // "frame ready", and a single CopyResource has no defined internal order.
            uint vertexRows = (clampedCount * TexelsPerVertex + TextureWidth - 1) / TextureWidth;
            if (vertexRows > 0) CopyRows(deviceContext, HeaderRows, HeaderRows + vertexRows);

            CopyRows(deviceContext, 0, HeaderRows);
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    /// <summary>
    ///     Bot: Packs a run of static vertices into their permanent place in the texture. Called only
    ///     when static geometry is first captured, never per frame.
    /// </summary>
    public void PublishStaticVertices(
        ID3D11DeviceContext* deviceContext,
        ID3D11Buffer* streamOutBuffer,
        uint firstVertex,
        uint vertexCount,
        SceneMaterialColourCapture materialColours)
    {
        if (deviceContext == null || streamOutBuffer == null || vertexCount == 0) return;
        if (!_resources.IsCreated) return;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return;

        try
        {
            if (!_resources.EnsureSourceShaderResourceView(device, streamOutBuffer)) return;

            // Bot: DrawCount 0 and no camera: this dispatch only moves vertices. The draw table and
            // camera tail belong to the frame publish.
            UpdateParams(deviceContext, vertexCount, drawCount: 0, cameraPresent: false, firstVertex);
            DispatchPack(deviceContext, materialColours, cameraConstantBuffer: 0, vertexCount);

            // Bot: The frame copy is sized to the frame's own vertices, so the static rows are copied
            // here or they never reach the consumer at all.
            uint firstRow = firstVertex * TexelsPerVertex / TextureWidth;
            uint lastRow  = ((firstVertex + vertexCount) * TexelsPerVertex - 1) / TextureWidth;

            CopyRows(deviceContext, HeaderRows + firstRow, HeaderRows + lastRow + 1);
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    private void DispatchPack(
        ID3D11DeviceContext* deviceContext,
        SceneMaterialColourCapture materialColours,
        nint cameraConstantBuffer,
        uint threadCount)
    {
        using (ComputeStageScope.Capture(deviceContext))
        {
            nint uav = _resources.UnorderedAccessView;
            uint uavInitialCount = 0;
            nint* constants = stackalloc nint[2];
            constants[0] = _resources.ParamsBuffer;
            constants[1] = cameraConstantBuffer;

            nint* views = stackalloc nint[6];
            views[0] = _resources.SourceShaderResourceView;
            views[1] = materialColours.ShaderResourceView;
            views[2] = materialColours.SlotShaderResourceView;
            views[3] = materialColours.ScalarShaderResourceView;
            views[4] = materialColours.AnimSlotShaderResourceView;
            views[5] = materialColours.AnimShaderResourceView;

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShader(deviceContext)
                .fnptr!(deviceContext, _resources.ComputeShader, 0, 0);
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetShaderResources(deviceContext).fnptr!(deviceContext, 0, 6, views);
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews(deviceContext)
                .fnptr!(deviceContext, 0, 1, &uav, &uavInitialCount);
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetConstantBuffers(deviceContext).fnptr!(deviceContext, 0, 2, constants);

            if (threadCount > 0)
            {
                uint groups = (threadCount + ComputeThreadGroupSize - 1) / ComputeThreadGroupSize;
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_Dispatch(deviceContext).fnptr!(deviceContext, groups, 1, 1);
            }

            // Unbind our UAV before the scope rebinds the game's: a resource cannot be bound as
            // a UAV and a copy source at the same time.
            nint nullView = 0;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CSSetUnorderedAccessViews(deviceContext)
                .fnptr!(deviceContext, 0, 1, &nullView, &uavInitialCount);
        }
    }

    private void UpdateParams(
        ID3D11DeviceContext* deviceContext, uint vertexCount, uint drawCount, bool cameraPresent, uint firstVertex)
    {
        uint* parameters = stackalloc uint[8];
        parameters[0] = vertexCount;
        parameters[1] = TextureWidth;
        parameters[2] = CanonicalVertex.StrideBytes;
        parameters[3] = cameraPresent ? 1u : 0u;
        parameters[4] = _frameSerial;
        parameters[5] = drawCount;
        parameters[6] = SceneDrawTableEncoder.AnimTableTexel;
        parameters[7] = firstVertex;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_UpdateSubresource(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)_resources.ParamsBuffer, 0, null, parameters, 32, 32);
    }

    private void CopyRows(ID3D11DeviceContext* deviceContext, uint top, uint bottom)
    {
        var box = new D3D11_BOX
        {
            left = 0, right = TextureWidth,
            top  = top, bottom = bottom,
            front = 0, back = 1,
        };
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext).fnptr!(
            deviceContext,
            (ID3D11Resource*)_resources.SharedTexture, 0, 0, top, 0,
            (ID3D11Resource*)_resources.PackTexture, 0, &box);
    }
}
