using System;
using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Captures every draw's post-transform vertex stream for a frame via stream output - one buffer,
// explicit per-draw offsets - and publishes it to UE5 at Present. Never issues draws itself; a
// pseudo-GS/SO target is bound and the game's own draw produces the data.
internal sealed unsafe class SceneDrawCapture
{
    private static uint StreamOutBufferBytes =>
        SceneGeometrySharedBuffer.MaxVertices * CanonicalVertex.StrideBytes;

    private const uint TopologyTriangleList  = 4;
    private const uint TopologyTriangleStrip = 5;

    private enum CaptureState { Idle, Capturing, AwaitingFinalize }

    internal sealed class DrawRecord
    {
        public required uint             VertexCount  { get; init; }
        public required uint             ByteOffset   { get; init; }
        public required int              TextureId    { get; init; }
        public required SceneBlendMode   BlendMode    { get; init; }
        public required FfxMainShader  MainShader   { get; init; }
        public required SceneEffectDraw   Effect       { get; init; }
        public required bool             HasSoftParticle { get; init; }

        public required int              MaterialSlot { get; init; }
        public required bool             HasAlphaThreshold { get; init; }
        public required bool             AlphaBlending { get; init; }
        public required int              AlphaThresholdComponent { get; init; }
        public required bool             DoubleSided  { get; init; }
        public required bool             Discards     { get; init; }
        public required bool             HasColor     { get; init; }
        public required nint             RenderTarget { get; init; } // pointer identity only

        // CHR_TEXTURE_ANIMATION: the six AnimSampler texture ids, -1 where unbound. The rects and
        // layer weights ride in the material slot's anim block.
        public int[]? AnimTextureIds { get; init; }

        public uint FirstVertex => ByteOffset / CanonicalVertex.StrideBytes;
    }

    private readonly FhLogger _logger;
    private readonly SoGeometryShaderCache _shaderCache;
    private readonly SceneGeometrySharedBuffer _sharedBuffer;
    private readonly SceneMaterialProbe _materialProbe;
    private readonly SceneTextureShare _textureShare;
    private readonly SceneBlendClassifier _blendClassifier;
    private readonly SceneCullClassifier _cullClassifier;
    private readonly SceneEffectClassifier _effectClassifier;
    private readonly MainShaderResolver _mainResolver;
    private readonly SceneMaterialParameters _materialParameters;
    private readonly SceneMaterialColourCapture _materialColourCapture;
    private readonly ConstantBufferShadow _shadow;
    private readonly Dictionary<nint, byte[]> _bytecodeByVertexShader = new();

    private readonly List<DrawRecord> _records = new();

    private ID3D11Buffer* _streamOutBuffer;

    // Bot: A draw reserves its stream-output region from its index count, but the geometry shader writes
    // only what it emits, and the consumer reads the whole region. Zeroing first turns the unwritten
    // tail into clip w = 0, which the consumer already discards, instead of last frame's vertices.
    private ID3D11Buffer* _zeroBuffer;
    private const uint ZeroBufferBytes = 1 << 20;
    private ID3D11DeviceContext* _captureContext;

    private const uint CameraBlockBytes = 48 * 4;

    private nint _publishCameraCb0;
    private bool _cameraCapturedThisFrame;

    private CaptureState _state = CaptureState.Idle;
    private uint _appendOffset;

    private readonly Dictionary<nint, int> _renderTargetCounts = new();

    private readonly Dictionary<(nint VertexBuffer, uint Start, uint Count, int BaseVertex), SceneBlendMode>
        _capturedRangesThisFrame = new();

    public SceneDrawCapture(FhLogger logger)
    {
        _logger       = logger;
        _shaderCache   = new SoGeometryShaderCache(logger);
        _sharedBuffer  = new SceneGeometrySharedBuffer(logger);
        _materialProbe = new SceneMaterialProbe();
        _textureShare  = new SceneTextureShare(logger);
        _blendClassifier = new SceneBlendClassifier(logger);
        _cullClassifier = new SceneCullClassifier();
        _effectClassifier = new SceneEffectClassifier();
        _mainResolver  = new MainShaderResolver();
        _materialParameters = new SceneMaterialParameters();
        _materialColourCapture = new SceneMaterialColourCapture(SceneGeometrySharedBuffer.MaxDraws);
        _shadow = new ConstantBufferShadow(logger);
    }

    public void OnVertexShaderCreated(VertexShaderCreatedEventArgs e)
    {
        _bytecodeByVertexShader[e.VertexShader] = e.Bytecode.ToArray();
        _effectClassifier.OnVertexShaderCreated(e);
    }

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        _effectClassifier.OnPixelShaderCreated(e);
        _blendClassifier.OnPixelShaderCreated(e);
        _mainResolver.OnPixelShaderCreated(e);
        _materialParameters.OnPixelShaderCreated(e);
    }

    public void OnTextureCreated(TextureCreatedEventArgs e)
    {
        _materialProbe.OnTextureCreated(e);
    }

    public void OnPlatformBound(FhModule owner, PlatformBoundEventArgs e)
    {
        _shadow.Install(owner, (ID3D11DeviceContext*)e.DeviceContext);
    }

    public void AdvanceLifecycle()
    {
        switch (_state)
        {
            case CaptureState.Capturing:
                _state = CaptureState.AwaitingFinalize;
                break;

            case CaptureState.Idle:
                BeginFrame();
                break;
        }
    }

    private void BeginFrame()
    {
        _textureShare.BeginFrame();
        _records.Clear();
        _capturedRangesThisFrame.Clear();
        _appendOffset  = 0;
        _cameraCapturedThisFrame = false;
        _state = CaptureState.Capturing;
    }

    public void OnDrawIndexed(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation)
    {
        if (deviceContext == null) return;

        if (_state == CaptureState.AwaitingFinalize)
        {
            FinalizeCapture(deviceContext);
            BeginFrame();
        }

        if (_state == CaptureState.Capturing) AppendDraw(deviceContext, indexCount, startIndexLocation, baseVertexLocation);
    }

    private void AppendDraw(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation)
    {
        nint boundGeometryShader = 0;
        uint classInstanceCount = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSGetShader(deviceContext)
            .fnptr!(deviceContext, &boundGeometryShader, 0, &classInstanceCount);

        bool gameOwnsGeometryShader =
            boundGeometryShader != 0 && !_shaderCache.IsOwnGeometryShader(boundGeometryShader);
        bool ownGeometryShaderStillBound = boundGeometryShader != 0 && !gameOwnsGeometryShader;

        if (boundGeometryShader != 0)
            FfxD3D11Calls.ComRelease(boundGeometryShader).fnptr!(boundGeometryShader);

        if (gameOwnsGeometryShader) return;

        if (!TryAppendDrawAndLeaveBindingsSet(deviceContext, indexCount, startIndexLocation, baseVertexLocation)
            && ownGeometryShaderStillBound)
        {
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_SOSetTargets(deviceContext).fnptr!(deviceContext, 0, null, null);
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext).fnptr!(deviceContext, 0, 0, 0);
        }
    }

    private bool TryAppendDrawAndLeaveBindingsSet(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation)
    {
        uint topology = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_IAGetPrimitiveTopology(deviceContext).fnptr!(deviceContext, &topology);

        if (!TryGetStreamedVertexCount(topology, indexCount, out uint vertexCount))
            return false;

        SceneDrawState state = SceneDrawState.Capture(deviceContext);

        ID3D11Device* device = null;
        if (state.VertexShader != 0)
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);

        if (state.VertexShader == 0 || device == null)
        {
            state.Release();
            return false;
        }

        try
        {
            // Bot: Classified before the layout is chosen: an effect's position lives in a different
            // register, so the capture declaration depends on the answer.
            SceneEffectDraw effect = _effectClassifier.Classify(deviceContext, state);

            _bytecodeByVertexShader.TryGetValue(state.VertexShader, out byte[]? bytecode);
            if (!_shaderCache.TryGetOrCreate(
                    device, state.VertexShader, bytecode ?? Array.Empty<byte>(),
                    effect.IsEffect, out SoCaptureLayout layout))
                return false;

            if (!EnsureStreamOutBuffer(device)) return false;
            if (effect.IsEffect && !EnsureZeroBuffer(device)) return false;

            uint requiredBytes = vertexCount * CanonicalVertex.StrideBytes;
            if (_appendOffset + requiredBytes > StreamOutBufferBytes) return false;

            // Bot: The effect capture shader drops whole triangles, so its reserved tail goes
            // unwritten; the scene path's pass-through emits every vertex and needs no fill.
            if (effect.IsEffect) ZeroFillStreamRegion(deviceContext, _appendOffset, requiredBytes);

            CaptureCameraBlock(deviceContext, device);

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext)
                .fnptr!(deviceContext, layout.GeometryShader, 0, 0);

            nint soTarget = (nint)_streamOutBuffer;
            uint soOffset = _appendOffset;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_SOSetTargets(deviceContext)
                .fnptr!(deviceContext, 1, &soTarget, &soOffset);

            nint boundVertexBuffer = GetBoundVertexBuffer(deviceContext);
            SceneBlendMode blendMode = _blendClassifier.Classify(state);

            var drawIdentity = (boundVertexBuffer, startIndexLocation, indexCount, baseVertexLocation);
            if (_capturedRangesThisFrame.TryGetValue(drawIdentity, out SceneBlendMode existingMode))
            {
                if (blendMode == SceneBlendMode.Translucent && existingMode != SceneBlendMode.Translucent)
                    return true;
            }
            else
            {
                _capturedRangesThisFrame[drawIdentity] = blendMode;
            }

            FfxMainShader mainShader = _mainResolver.Resolve(state.PixelShader);
            bool hasMaterialColour =
                _materialParameters.TryGetMaterialColourOffset(state.PixelShader, out uint materialColourOffset);
            bool hasAlphaThreshold =
                _materialParameters.TryGetAlphaThresholdOffset(state.PixelShader, out uint alphaThresholdOffset);
            bool hasAnimLayers =
                _materialParameters.TryGetAnimBlockOffset(state.PixelShader, out uint animBlockOffset);
            bool hasSoftParticleConstants =
                _materialParameters.TryGetSoftParticleOffset(state.PixelShader, out uint softParticleOffset);

            // Bot: MaterialColour wins the one material slot a draw gets, so a blob carrying both
            // would publish the colour block and have it read as soft-particle constants.
            bool hasSoftParticle = effect.IsEffect && hasSoftParticleConstants && !hasMaterialColour;

            bool alphaBlending = _blendClassifier.IsAlphaBlending(state);
            bool doubleSided = _cullClassifier.IsDoubleSided(deviceContext);
            bool discards = _blendClassifier.DoesPixelShaderDiscard(state.PixelShader);

            // Bot: An effect's artwork register comes from its own blob's RDEF: permutations that sample
            // depth bind ZBufferSampler at t0 and artwork at t1, the rest bind artwork at t0, and
            // the tint-only models sample none.
            int textureId = !effect.IsEffect
                ? _materialProbe.ResolveTextureId(deviceContext, device, _textureShare, 0u)
                : effect.ArtworkRegister >= 0
                    ? _materialProbe.ResolveTextureId(
                          deviceContext, device, _textureShare, (uint)effect.ArtworkRegister)
                    : -1;
            int[]? animTextureIds = hasAnimLayers ? ResolveAnimTextureIds(deviceContext, device) : null;

            // Per draw, not per group: materials sharing a texture atlas differ only in cb0.
            int materialSlot = hasMaterialColour
                ? CaptureMaterial(deviceContext, device, materialColourOffset,
                                  hasAlphaThreshold ? (int)alphaThresholdOffset : -1,
                                  hasAnimLayers ? (int)animBlockOffset : -1)
                : hasSoftParticle
                    ? CaptureSoftParticleBlock(deviceContext, device, softParticleOffset)
                    : -1;

            // The anim block travels in the material slot, so layers need one to have been taken.
            if (materialSlot < 0) animTextureIds = null;

            _records.Add(new DrawRecord
            {
                VertexCount  = vertexCount,
                ByteOffset   = _appendOffset,
                TextureId    = textureId,
                BlendMode    = blendMode,
                MainShader   = mainShader,
                Effect       = effect,
                MaterialSlot = materialSlot,
                HasAlphaThreshold = hasAlphaThreshold,
                HasSoftParticle = hasSoftParticle && materialSlot >= 0,
                AlphaBlending = alphaBlending,
                AlphaThresholdComponent = (int)(alphaThresholdOffset & 15u) / 4,
                DoubleSided  = doubleSided,
                Discards     = discards,
                HasColor     = layout.HasColor,
                RenderTarget = GetCurrentRenderTarget(deviceContext),
                AnimTextureIds = animTextureIds,
            });

            _appendOffset  += requiredBytes;
            _captureContext = deviceContext;
            return true;
        }
        finally
        {
            state.Release();
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    public void FinalizeAtPresent()
    {
        if (_state != CaptureState.Capturing && _state != CaptureState.AwaitingFinalize) return;
        if (_captureContext == null) return;

        FinalizeCapture(_captureContext);
    }

    private void FinalizeCapture(ID3D11DeviceContext* deviceContext)
    {
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_SOSetTargets(deviceContext).fnptr!(deviceContext, 0, null, null);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext).fnptr!(deviceContext, 0, 0, 0);

        PublishToSharedBuffer(deviceContext);
        _blendClassifier.EndFrame(_records.Count);
        _state = CaptureState.Idle;
    }

    private void PublishToSharedBuffer(ID3D11DeviceContext* deviceContext)
    {
        if (_streamOutBuffer == null || _appendOffset == 0) return;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return;

        try
        {
            if (!_sharedBuffer.EnsureCreated(device)) return;

            _renderTargetCounts.Clear();
            foreach (DrawRecord record in _records)
            {
                _renderTargetCounts[record.RenderTarget] = _renderTargetCounts.GetValueOrDefault(record.RenderTarget) + 1;
            }

            nint dominantTarget = 0;
            int dominantCount = 0;
            foreach ((nint target, int count) in _renderTargetCounts)
            {
                if (count > dominantCount)
                {
                    dominantCount  = count;
                    dominantTarget = target;
                }
            }

            List<DrawRecord> publishedRecords = _records;
            if (dominantCount < _records.Count)
            {
                publishedRecords = new List<DrawRecord>(dominantCount);
                foreach (DrawRecord record in _records)
                {
                    if (record.RenderTarget == dominantTarget) publishedRecords.Add(record);
                }
            }

            _materialColourCapture.Upload(deviceContext, (uint)_records.Count);

            uint vertexCount = _appendOffset / CanonicalVertex.StrideBytes;
            _sharedBuffer.Publish(deviceContext, _streamOutBuffer, vertexCount, publishedRecords,
                                  _publishCameraCb0, _materialColourCapture);

            if (_publishCameraCb0 != 0)
            {
                FfxD3D11Calls.ComRelease(_publishCameraCb0).fnptr!(_publishCameraCb0);
                _publishCameraCb0 = 0;
            }
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    private void CaptureCameraBlock(ID3D11DeviceContext* deviceContext, ID3D11Device* device)
    {
        if (_cameraCapturedThisFrame) return;

        ID3D11Buffer* cb0 = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_VSGetConstantBuffers(deviceContext).fnptr!(deviceContext, 0, 1, &cb0);
        if (cb0 == null) return;

        try
        {
            D3D11_BUFFER_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(cb0).fnptr!(cb0, &desc);
            if (desc.ByteWidth < CameraBlockBytes) return;

            _cameraCapturedThisFrame = true;

            if (_publishCameraCb0 != 0) FfxD3D11Calls.ComRelease(_publishCameraCb0).fnptr!(_publishCameraCb0);
            _publishCameraCb0 = (nint)cb0;
            FfxD3D11Calls.ComAddRef(_publishCameraCb0).fnptr!(_publishCameraCb0);
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)cb0).fnptr!((nint)cb0);
        }
    }

    private static bool TryGetStreamedVertexCount(uint topology, uint indexCount, out uint vertexCount)
    {
        switch (topology)
        {
            case TopologyTriangleList:
                vertexCount = indexCount - indexCount % 3;
                return vertexCount > 0;

            case TopologyTriangleStrip:
                vertexCount = indexCount >= 3 ? (indexCount - 2) * 3 : 0;
                return vertexCount > 0;

            default:
                vertexCount = 0;
                return false;
        }
    }

    private bool EnsureZeroBuffer(ID3D11Device* device)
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

    private void ZeroFillStreamRegion(ID3D11DeviceContext* deviceContext, uint byteOffset, uint byteCount)
    {
        for (uint written = 0; written < byteCount; written += ZeroBufferBytes)
        {
            uint chunk = Math.Min(ZeroBufferBytes, byteCount - written);
            var box = new D3D11_BOX { left = 0, right = chunk, top = 0, bottom = 1, front = 0, back = 1 };

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext).fnptr!(
                deviceContext,
                (ID3D11Resource*)_streamOutBuffer, 0, byteOffset + written, 0, 0,
                (ID3D11Resource*)_zeroBuffer, 0, &box);
        }
    }

    private bool EnsureStreamOutBuffer(ID3D11Device* device)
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

    private static nint GetBoundVertexBuffer(ID3D11DeviceContext* deviceContext)
    {
        ID3D11Buffer* vertexBuffer = null;
        uint stride = 0;
        uint offset = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_IAGetVertexBuffers(deviceContext)
            .fnptr!(deviceContext, 0, 1, &vertexBuffer, &stride, &offset);
        if (vertexBuffer == null) return 0;

        nint key = (nint)vertexBuffer;
        FfxD3D11Calls.ComRelease(key).fnptr!(key);
        return key;
    }

    private static nint GetCurrentRenderTarget(ID3D11DeviceContext* deviceContext)
    {
        ID3D11RenderTargetView* renderTargetView = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetRenderTargets(deviceContext)
            .fnptr!(deviceContext, 1, &renderTargetView, null);
        if (renderTargetView == null) return 0;

        nint key = (nint)renderTargetView;
        FfxD3D11Calls.ComRelease(key).fnptr!(key);
        return key;
    }

    // AnimSampler..AnimSampler6 sit at t1-t6, so slot n holds layer n's texture.
    private int[]? ResolveAnimTextureIds(ID3D11DeviceContext* deviceContext, ID3D11Device* device)
    {
        int[] ids = new int[SceneGeometrySharedBuffer.AnimLayerCount];
        bool any = false;

        for (uint layer = 0; layer < ids.Length; layer++)
        {
            ids[layer] = _materialProbe.ResolveTextureId(deviceContext, device, _textureShare, layer + 1);
            any |= ids[layer] >= 0;
        }

        return any ? ids : null;
    }

    private int CaptureSoftParticleBlock(
        ID3D11DeviceContext* deviceContext, ID3D11Device* device, uint blockOffset)
    {
        if (!_materialColourCapture.EnsureCreated(device)) return -1;

        ID3D11Buffer* constantBuffer = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetConstantBuffers(deviceContext)
            .fnptr!(deviceContext, 0, 1, &constantBuffer);
        if (constantBuffer == null) return -1;

        try
        {
            if (!TrackConstantBuffer(constantBuffer, out uint byteWidth)) return -1;
            if (blockOffset + SceneMaterialColourCapture.SpanBytes > byteWidth) return -1;

            byte* span = stackalloc byte[(int)SceneMaterialParameters.AnimBlockBytes];
            if (!_shadow.TryRead((nint)constantBuffer, blockOffset, SceneMaterialColourCapture.SpanBytes, span))
                return -1;

            int slot = _records.Count;
            _materialColourCapture.WriteScalarBlock((uint)slot, span);
            return slot;
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)constantBuffer).fnptr!((nint)constantBuffer);
        }
    }

    // Read from the CPU shadow rather than copied on the GPU: a CopySubresourceRegion per span cost
    // ~2.7us apiece in command and barrier overhead, for sixteen bytes. See docs/bot/ffx-gpu-budget.md.
    private int CaptureMaterial(
        ID3D11DeviceContext* deviceContext, ID3D11Device* device, uint colourOffset, int alphaThresholdOffset,
        int animBlockOffset)
    {
        if (!_materialColourCapture.EnsureCreated(device)) return -1;

        ID3D11Buffer* constantBuffer = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetConstantBuffers(deviceContext)
            .fnptr!(deviceContext, 0, 1, &constantBuffer);
        if (constantBuffer == null) return -1;

        try
        {
            if (!TrackConstantBuffer(constantBuffer, out uint byteWidth)) return -1;
            if (colourOffset + SceneMaterialColourCapture.SpanBytes > byteWidth) return -1;

            byte* span = stackalloc byte[(int)SceneMaterialParameters.AnimBlockBytes];
            if (!_shadow.TryRead((nint)constantBuffer, colourOffset, SceneMaterialColourCapture.SpanBytes, span))
                return -1;

            int slot = _records.Count;
            _materialColourCapture.WriteColour((uint)slot, span);

            // Whole 16-byte blocks, so align down and let the consumer pick the component.
            if (alphaThresholdOffset >= 0)
            {
                uint scalarBlock = (uint)alphaThresholdOffset & ~15u;
                if (scalarBlock + SceneMaterialColourCapture.SpanBytes <= byteWidth
                 && _shadow.TryRead((nint)constantBuffer, scalarBlock,
                                    SceneMaterialColourCapture.SpanBytes, span))
                    _materialColourCapture.WriteScalarBlock((uint)slot, span);
            }

            if (animBlockOffset >= 0
             && (uint)animBlockOffset + SceneMaterialParameters.AnimBlockBytes <= byteWidth
             && _shadow.TryRead((nint)constantBuffer, (uint)animBlockOffset,
                                SceneMaterialParameters.AnimBlockBytes, span))
                _materialColourCapture.WriteAnimBlock((uint)slot, span);

            return slot;
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)constantBuffer).fnptr!((nint)constantBuffer);
        }
    }

    // Registering costs one GetDesc; the shadow needs the width to know how much to snapshot.
    private bool TrackConstantBuffer(ID3D11Buffer* constantBuffer, out uint byteWidth)
    {
        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(constantBuffer).fnptr!(constantBuffer, &desc);

        byteWidth = desc.ByteWidth;
        _shadow.Track((nint)constantBuffer, desc.ByteWidth);
        return byteWidth != 0;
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
