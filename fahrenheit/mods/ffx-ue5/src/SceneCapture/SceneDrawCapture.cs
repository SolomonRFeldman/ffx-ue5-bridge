using System;
using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Routes each of the game's draws: world geometry replays into the pixel mirror, effect draws
// are captured in clip space via stream output - one buffer, explicit per-draw offsets - and
// published to UE5 at Present. Never issues draws of its own; a pseudo-GS/SO target is bound and the
// game's own draw produces the data.
internal sealed unsafe class SceneDrawCapture
{
    private const uint TopologyTriangleList  = 4;
    private const uint TopologyTriangleStrip = 5;

    private enum CaptureState { Idle, Capturing, AwaitingFinalize }

    private readonly FhLogger _logger;
    private readonly SoGeometryShaderCache _shaderCache;
    private readonly EffectFrameSharedBuffer _sharedBuffer;
    private readonly SceneMaterialProbe _materialProbe;
    private readonly SceneTextureShare _textureShare;
    private readonly SceneEffectClassifier _effectClassifier;
    private readonly MainShaderResolver _mainResolver;
    private readonly SceneMaterialParameters _materialParameters;
    private readonly SceneMaterialColourCapture _materialColourCapture;
    private readonly SceneMaterialSlotCapture _materialSlots;
    private readonly ConstantBufferShadow _shadow;
    private readonly PipelineStateShadow _pipeline;
    private readonly SceneCaptureBuffers _buffers;
    private readonly MeshGeometryIdentity _geometryIdentity;
    private readonly SceneGeneration _sceneGeneration;
    private readonly MeshIdentityTracker _identity;
    private readonly SceneCameraCapture _camera;
    private readonly SceneDrawRecordBuilder _recordBuilder;
    private readonly BackdropDepthCapture _backdropDepth;
    private readonly BackdropCamera _backdropCamera;
    private readonly SceneMirrorRenderer _mirror;
    private readonly SceneFramePublisher _publisher;
    private readonly CameraLatchChannel _cameraLatch;
    private readonly ScreenFilterStateChannel _filterState = new();
    private readonly ActorPlacementChannel _actorPlacement = new();
    private readonly ScreenShaderCapture _screenShaders;

    private readonly Dictionary<nint, byte[]> _bytecodeByVertexShader = new();

    private readonly List<SceneDrawRecord> _records = new();

    private ID3D11DeviceContext* _captureContext;

    // Bot: The context's device never changes, and asking for it costs an addref and a release on
    // every captured draw. Held for the process; the device outlives the capture either way.
    private ID3D11Device* _device;

    private CaptureState _state = CaptureState.Idle;
    private uint _appendOffset;

    public SceneDrawCapture(FhLogger logger)
    {
        _logger       = logger;
        _shaderCache   = new SoGeometryShaderCache(logger);
        _sharedBuffer  = new EffectFrameSharedBuffer(logger);
        _materialProbe = new SceneMaterialProbe();
        _textureShare  = new SceneTextureShare(logger);
        _effectClassifier = new SceneEffectClassifier();
        _mainResolver  = new MainShaderResolver();
        _materialParameters = new SceneMaterialParameters();
        _materialColourCapture = new SceneMaterialColourCapture(EffectFrameSharedBuffer.MaxDraws);
        _shadow = new ConstantBufferShadow(logger);
        _camera = new SceneCameraCapture(_shadow);
        _pipeline = new PipelineStateShadow(logger);
        _buffers = new SceneCaptureBuffers(logger);
        _materialSlots = new SceneMaterialSlotCapture(_pipeline, _shadow, _materialColourCapture);
        _geometryIdentity = new MeshGeometryIdentity(logger);
        _sceneGeneration = new SceneGeneration(logger);
        _identity = new MeshIdentityTracker(logger, _geometryIdentity);
        _recordBuilder = new SceneDrawRecordBuilder(
            _pipeline, _mainResolver, _materialParameters, _materialSlots, _materialProbe, _textureShare);
        _backdropDepth = new BackdropDepthCapture(_shadow);
        _backdropCamera = new BackdropCamera();
        _mirror = new SceneMirrorRenderer(logger);
        _publisher = new SceneFramePublisher(
            _sharedBuffer, _buffers, _materialColourCapture, _camera);
        _cameraLatch = new CameraLatchChannel(_shadow, logger);
        _screenShaders = new ScreenShaderCapture(_pipeline, _shadow);
        _filterState.Open(logger);
        _actorPlacement.Open(logger);
    }

    // Bot: Game-function hooks install at load rather than when the device appears.
    public void Install(FhModule owner)
    {
        _identity.Install(owner);
        _sceneGeneration.Install(owner);
    }

    public void OnVertexShaderCreated(VertexShaderCreatedEventArgs e)
    {
        _bytecodeByVertexShader[e.VertexShader] = e.Bytecode.ToArray();
        _effectClassifier.OnVertexShaderCreated(e);
    }

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        _effectClassifier.OnPixelShaderCreated(e);
        _mainResolver.OnPixelShaderCreated(e);
        _materialParameters.OnPixelShaderCreated(e);
        _screenShaders.OnPixelShaderCreated(e);
    }

    public void OnTextureCreated(TextureCreatedEventArgs e)
    {
        _materialProbe.OnTextureCreated(e);
    }

    // Bot: The flush makes meshes suppressed mid-scene disappear instead of lingering as stale builds.
    public void ApplySuppression(IReadOnlyList<(string Cluster, string Shape)> entries)
    {
        _geometryIdentity.SetSuppression(entries);
        _sceneGeneration.Bump();
    }

    public void OnPlatformBound(FhModule owner, PlatformBoundEventArgs e)
    {
        var deviceContext = (ID3D11DeviceContext*)e.DeviceContext;

        _shadow.Install(owner, deviceContext);
        _pipeline.Install(owner, deviceContext);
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
        int previousGeneration = _sceneGeneration.Current;
        _sceneGeneration.OnFrame();

        // Bot: A released scene takes its identity with it: mesh and buffer addresses recycle, so
        // everything re-resolves from live observations.
        if (_sceneGeneration.Current != previousGeneration) _geometryIdentity.Reset();

        FfxUiRooms.OnFrame(_sceneGeneration.Current);

        _records.Clear();
        _appendOffset  = 0;
        _buffers.BeginFrame();
        _camera.BeginFrame();
        _backdropDepth.BeginFrame();
        _state = CaptureState.Capturing;
    }

    public void OnDrawIndexed(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation,
        nint pixelShader)
    {
        if (deviceContext == null) return;

        if (_mirror.IsReplaying) return;

        if (_state == CaptureState.AwaitingFinalize)
        {
            FinalizeCapture(deviceContext);
            BeginFrame();
        }

        if (_state == CaptureState.Capturing)
            AppendDraw(deviceContext, indexCount, startIndexLocation, baseVertexLocation, pixelShader);
    }

    public void OnDraw(nint pixelShader)
    {
        FfxMainShader main = _mainResolver.Resolve(pixelShader);

        _screenShaders.NoteDraw(main, pixelShader);
    }

    private void AppendDraw(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation,
        nint pixelShader)
    {
        nint boundGeometryShader = _pipeline.GeometryShader;

        bool gameOwnsGeometryShader =
            boundGeometryShader != 0 && !_shaderCache.IsOwnGeometryShader(boundGeometryShader);
        bool ownGeometryShaderStillBound = boundGeometryShader != 0 && !gameOwnsGeometryShader;

        if (gameOwnsGeometryShader) return;

        FfxMainShader main = _mainResolver.Resolve(pixelShader);

        // Bot: A UI room's prerendered layers are interface, replayed by the UI mirror.
        if (main == FfxMainShader.Prerendered && FfxUiRooms.UiScreenActive) return;

        if (SceneMirrorRenderer.ShouldMirror(main))
        {
            if (ownGeometryShaderStillBound) ClearOwnStreamOutBindings(deviceContext);

            _geometryIdentity.NoteBoundVertexBuffer(_pipeline.VertexBuffer);

            if (main == FfxMainShader.Prerendered) CaptureBackdropDepth();

            if (!_geometryIdentity.IsSuppressed(_pipeline.VertexBuffer))
            {
                CaptureCamera(deviceContext);
                _mirror.Replay(
                    deviceContext, _pipeline.RenderTargetView,
                    indexCount, startIndexLocation, baseVertexLocation);
            }
            return;
        }

        if (!TryAppendDrawAndLeaveBindingsSet(
                deviceContext, indexCount, startIndexLocation, baseVertexLocation, pixelShader)
            && ownGeometryShaderStillBound)
        {
            ClearOwnStreamOutBindings(deviceContext);
        }
    }

    private static void ClearOwnStreamOutBindings(ID3D11DeviceContext* deviceContext)
    {
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_SOSetTargets(deviceContext).fnptr!(deviceContext, 0, null, null);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext).fnptr!(deviceContext, 0, 0, 0);
    }

    private bool TryAppendDrawAndLeaveBindingsSet(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation,
        nint pixelShader)
    {
        if (!TryGetStreamedVertexCount(_pipeline.PrimitiveTopology, indexCount, out uint vertexCount))
            return false;

        SceneDrawState state = SceneDrawState.From(_pipeline, pixelShader);
        if (state.VertexShader == 0) return false;

        // Bot: A suppressed identity stops being captured; the game still draws it natively.
        if (_geometryIdentity.IsSuppressed(_pipeline.VertexBuffer)) return false;

        ID3D11Device* device = ResolveDevice(deviceContext);
        if (device == null) return false;

        {
            // Bot: Classified before the layout is chosen: an effect's position lives in a different
            // register, so the capture declaration depends on the answer.
            SceneEffectDraw effect = _effectClassifier.Classify(
                state, _pipeline.DepthStencilState, _mainResolver.Resolve(state.PixelShader));

            if (!effect.IsEffect) return false;

            _bytecodeByVertexShader.TryGetValue(state.VertexShader, out byte[]? bytecode);

            if (!_shaderCache.TryGetOrCreate(
                    device, state.VertexShader, bytecode ?? Array.Empty<byte>(),
                    out SoCaptureLayout layout))
                return false;

            if (!_buffers.EnsureStreamOutBuffer(device)) return false;
            if (!_buffers.EnsureZeroBuffer(device)) return false;

            _geometryIdentity.NoteBoundVertexBuffer(_pipeline.VertexBuffer);

            uint requiredBytes = vertexCount * CanonicalVertex.StrideBytes;
            const uint regionEnd = EffectFrameSharedBuffer.MaxVertices * CanonicalVertex.StrideBytes;

            uint appendAt = _appendOffset;
            if (appendAt + requiredBytes > regionEnd) return false;

            // Bot: The capture shader drops whole triangles, so its reserved tail goes unwritten.
            _buffers.ZeroFillStreamRegion(deviceContext, appendAt, requiredBytes);

            CaptureCamera(deviceContext);

            // Bot: The shadow knows what is bound, and a run of captured draws shares one capture
            // shader; only the stream-output offset has to move between them.
            if (_pipeline.GeometryShader != layout.GeometryShader)
            {
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext)
                    .fnptr!(deviceContext, layout.GeometryShader, 0, 0);
            }

            nint soTarget = (nint)_buffers.StreamOut;
            uint soOffset = appendAt;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_SOSetTargets(deviceContext)
                .fnptr!(deviceContext, 1, &soTarget, &soOffset);

            _records.Add(_recordBuilder.Build(
                device, deviceContext, state, effect, vertexCount, appendAt, _records.Count));

            _appendOffset += requiredBytes;

            _captureContext = deviceContext;
            return true;
        }
    }

    private ID3D11Device* ResolveDevice(ID3D11DeviceContext* deviceContext)
    {
        if (_device != null) return _device;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);

        _device = device;
        return _device;
    }

    public void FinalizeAtPresent()
    {
        if (_state != CaptureState.Capturing && _state != CaptureState.AwaitingFinalize) return;
        if (_captureContext == null) return;

        FinalizeCapture(_captureContext);
    }

    private void CaptureBackdropDepth()
    {
        _bytecodeByVertexShader.TryGetValue(_pipeline.VertexShader, out byte[]? bytecode);
        _backdropDepth.CaptureFrom(_pipeline.PixelConstantBuffer, bytecode);
    }

    private void CaptureCamera(ID3D11DeviceContext* deviceContext)
    {
        if (_camera.CaptureFrom(deviceContext))
        {
            _cameraLatch.CaptureFromShadow(_camera.ConstantBuffer, _camera.ConstantBufferByteWidth);
        }
    }

    private void FinalizeCapture(ID3D11DeviceContext* deviceContext)
    {
        ClearOwnStreamOutBindings(deviceContext);

        PublishBackdropCamera();
        _cameraLatch.PublishAtPresent();
        _filterState.Publish(_cameraLatch.CurrentFrameId, _screenShaders.Take());
        _actorPlacement.Publish(_cameraLatch.CurrentFrameId);

        _mirror.Publish(deviceContext, _cameraLatch.CurrentFrameId);
        _publisher.Publish(deviceContext, _records, _appendOffset);
        _state = CaptureState.Idle;
    }

    private void PublishBackdropCamera()
    {
        if (_camera.HasCameraThisFrame || !_backdropDepth.CapturedThisFrame) return;
        if (!_backdropCamera.TryBuild(_backdropDepth.Current)) return;

        _cameraLatch.CaptureBlock(_backdropCamera.Block);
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
}
