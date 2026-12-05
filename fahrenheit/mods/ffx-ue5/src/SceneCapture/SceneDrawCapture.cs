using System;
using System.Collections.Generic;
using System.Threading;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Routes each of the game's draws: world geometry replays into the pixel mirror, effect draws
// are captured in clip space via stream output - one buffer, explicit per-draw offsets - and
// published to UE5 at Present. Never issues draws of its own; a pseudo-GS/SO target is bound and the
// game's own draw produces the data.
internal sealed unsafe class SceneDrawCapture
{
    private const uint TopologyTriangleList  = 4;
    private const uint TopologyTriangleStrip = 5;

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
    private readonly GameClearColours _clearColours;
    private readonly GameScreen _screen;
    private readonly SceneCaptureBuffers _buffers;
    private readonly MeshGeometryIdentity _geometryIdentity;
    private readonly MeshDrawScope _drawScope;
    private readonly SceneGeneration _sceneGeneration;
    private readonly MeshIdentityTracker _identity;
    private readonly SceneCameraCapture _camera;
    private readonly SceneDrawRecordBuilder _recordBuilder;
    private readonly BackdropDepthCapture _backdropDepth;
    private readonly BackdropCamera _backdropCamera;
    private readonly SceneMirrorRenderer _mirror;
    private readonly SceneFramePublisher _publisher;
    private readonly DrawnCameraBlock _drawnCamera;
    private readonly ActorPlacementChannel _actorPlacement;
    private readonly NativeDrawGate _nativeDraws;
    private readonly EffectReplacement _effectReplacement;
    private readonly RealizedModelMirror _realizedModels;
    private readonly ChrTextureAnimationCapture _textureAnimation;

    private readonly Dictionary<nint, byte[]> _bytecodeByVertexShader = new();

    private readonly List<SceneDrawRecord> _records = new();

    private ID3D11DeviceContext* _captureContext;

    // Bot: The context's device never changes, and asking for it costs an addref and a release on
    // every captured draw. Held for the process; the device outlives the capture either way.
    private ID3D11Device* _device;

    private uint _appendOffset;


    private readonly EarlyCamera _earlyCamera = new();
    private readonly EarlyFrameChannel _earlyFrame;
    private readonly PublishedCameras _publishedCameras = new();

    public SceneDrawCapture(FhLogger logger)
    {
        _logger       = logger;
        _earlyFrame = new EarlyFrameChannel(logger);
        _shaderCache   = new SoGeometryShaderCache(logger);
        _sharedBuffer  = new EffectFrameSharedBuffer(logger);
        _materialProbe = new SceneMaterialProbe();
        _pipeline = new PipelineStateShadow(logger);
        _clearColours = new GameClearColours(logger);
        _screen = new GameScreen(logger);
        MirrorFrame.UseScreen(_screen);
        _nativeDraws = new NativeDrawGate(logger, _pipeline, _shaderCache);
        _textureShare  = new SceneTextureShare(logger, _nativeDraws);
        _effectClassifier = new SceneEffectClassifier();
        _mainResolver  = new MainShaderResolver();
        _materialParameters = new SceneMaterialParameters();
        _materialColourCapture = new SceneMaterialColourCapture(EffectFrameSharedBuffer.MaxDraws);
        _shadow = new ConstantBufferShadow(logger);
        _camera = new SceneCameraCapture(_shadow);
        _buffers = new SceneCaptureBuffers(logger);
        BoundPixelConstants pixelConstants = new(_pipeline, _shadow);
        _materialSlots = new SceneMaterialSlotCapture(pixelConstants, _materialColourCapture);
        _geometryIdentity = new MeshGeometryIdentity(logger);
        _drawScope = new MeshDrawScope(logger);
        _sceneGeneration = new SceneGeneration(ClusterSourceMap.Shared);
        _identity = new MeshIdentityTracker(logger, _geometryIdentity);
        _recordBuilder = new SceneDrawRecordBuilder(
            logger, _pipeline, _mainResolver, _materialParameters, _materialSlots, _materialProbe, _textureShare);
        _backdropDepth = new BackdropDepthCapture(_shadow);
        _backdropCamera = new BackdropCamera();
        _mirror = new SceneMirrorRenderer(logger, _clearColours);
        _publisher = new SceneFramePublisher(
            _sharedBuffer, _buffers, _materialColourCapture, _camera);
        _drawnCamera = new DrawnCameraBlock(_shadow);
        _effectReplacement = new EffectReplacement(logger);
        _actorPlacement = new ActorPlacementChannel(logger);
        _actorPlacement.Open(logger);
        _textureAnimation = new ChrTextureAnimationCapture(_pipeline, pixelConstants);
        _realizedModels = new RealizedModelMirror(
            logger, _pipeline, pixelConstants, _materialParameters, _textureAnimation, _materialProbe, _textureShare);
        _realizedModels.Open();
    }

    // Bot: Game-function hooks install at load rather than when the device appears.
    public void Install(FhModule owner)
    {
        _identity.Install(owner);
        _drawScope.Install(owner);
        _nativeDraws.InstallAtLoad(owner);
        _effectReplacement.Install(owner);
        _actorPlacement.Install(owner);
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
        _textureAnimation.OnPixelShaderCreated(e);
    }

    public void OnTextureCreated(TextureCreatedEventArgs e)
    {
        _materialProbe.OnTextureCreated(e);
    }

    // Bot: The flush makes meshes suppressed mid-scene disappear instead of lingering as stale builds.
    public void ApplySuppression(SuppressionSnapshot snapshot)
    {
        _geometryIdentity.SetSuppression(snapshot.Shapes);
        _effectReplacement.ApplySuppression(snapshot);
        _sceneGeneration.Bump();
    }

    public void OnPlatformBound(FhModule owner, PlatformBoundEventArgs e)
    {
        var deviceContext = (ID3D11DeviceContext*)e.DeviceContext;

        _shadow.Install(owner, deviceContext);
        _pipeline.Install(owner, deviceContext);
        _clearColours.Install(owner, deviceContext);
        _screen.Bind(e.SwapChain);
        _nativeDraws.Install(owner, deviceContext, e.SwapChain);
        _realizedModels.OnPlatformBound(e.Device);
    }

    // Bot: Game thread. FFX renders each frame on its own thread while the game thread runs ahead, so
    // a game update says nothing about where a rendered frame begins or ends.
    public void OnGameUpdate()
    {
        int previousGeneration = _sceneGeneration.Current;
        _sceneGeneration.OnFrame();

        // Bot: A released scene takes its identity with it: mesh and buffer addresses recycle, so
        // everything re-resolves from live observations.
        if (_sceneGeneration.Current != previousGeneration) _geometryIdentity.Reset();

        _effectReplacement.OnGameUpdate(SceneIdentitySource.ReadLevelName());
        _realizedModels.Sync();

        FfxUiRooms.OnFrame(_sceneGeneration.Current);
    }

    // Bot: Game thread, at PostUpdate. Placements are final by now (measured equal to Present's), and the camera
    // comes from game state, so UE5 takes both under this update's frameId before FFX draws it.
    public void PublishEarlyFrame()
    {
        uint frameId = FrameSequence.Current;
        EarlyCameraSample camera = _earlyCamera.Read();
        _publishedCameras.Put(frameId, camera);
        _actorPlacement.Publish(frameId);

        uint step = FrameGateChannel.Consumed;
        _earlyFrame.Publish(step, frameId, camera.Block);
    }

    // Bot: Render thread. A captured frame is exactly the draws FFX presents together.
    private void BeginFrame()
    {
        _textureShare.BeginFrame();
        _records.Clear();
        _appendOffset  = 0;
        _buffers.BeginFrame();
        _camera.BeginFrame();
        _backdropDepth.BeginFrame();
    }

    public void OnDrawIndexed(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation,
        nint pixelShader)
    {
        if (deviceContext == null) return;

        if (_mirror.IsReplaying) return;

        _nativeDraws.BeginDraw();
        _captureContext = deviceContext;
        _realizedModels.OnDraw(deviceContext, ResolveDevice(deviceContext), _drawScope.CurrentSegment, pixelShader);
        AppendDraw(deviceContext, indexCount, startIndexLocation, baseVertexLocation, pixelShader);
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

        // Bot: Only the scene, its transparent pass, the swirl's glass and the distortions are UE5's to draw; the
        // interface, movie and fades are the frame layers' own.
        FrameLayerKind layer = FrameLayerMarkers.CurrentKind;
        if (layer is not (FrameLayerKind.Scene or FrameLayerKind.Transparent or FrameLayerKind.Transition
            or FrameLayerKind.Distortion))
        {
            if (ownGeometryShaderStillBound) ClearOwnStreamOutBindings(deviceContext);
            return;
        }

        FfxMainShader main = _mainResolver.Resolve(pixelShader);

        // Bot: A UI room's prerendered layers are interface, replayed by the UI mirror.
        if (main == FfxMainShader.Prerendered && FfxUiRooms.UiScreenActive) return;

        if (SceneMirrorRenderer.ShouldMirror(main))
        {
            if (ownGeometryShaderStillBound) ClearOwnStreamOutBindings(deviceContext);

            if (main == FfxMainShader.Prerendered) CaptureBackdropDepth();

            // Bot: Suppressed draws still supply the camera: the few draws left in a replaced room can
            // carry a cb0 of another layout that passes for a camera.
            CaptureCamera(deviceContext);

            if (!_geometryIdentity.IsSuppressed(_drawScope.CurrentSegment))
            {
                _mirror.Replay(
                    deviceContext, _pipeline.RenderTargetView, _pipeline.DepthStencilState, _pipeline.StencilRef,
                    drawsOwnSurface: main != FfxMainShader.Chry0shadow, refracts: _mainResolver.Refracts(pixelShader),
                    indexCount, startIndexLocation, baseVertexLocation);
            }
            else
            {
                _nativeDraws.MarkSuppressed();
            }
            return;
        }

        if (_geometryIdentity.IsSuppressed(_drawScope.CurrentSegment) || _effectReplacement.CurrentDrawSuppressed)
            _nativeDraws.MarkSuppressed();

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
        if (_geometryIdentity.IsSuppressed(_drawScope.CurrentSegment)) return false;
        if (_effectReplacement.CurrentDrawSuppressed) return false;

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
        _nativeDraws.EndFrame();

        if (_captureContext == null)
        {
            FrameSequence.TakeForPresent(out _);
            MirrorFrame.Abandon();
            return;
        }

        FinalizeCapture(_captureContext);
        BeginFrame();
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
            _drawnCamera.CaptureFromShadow(_camera.ConstantBuffer, _camera.ConstantBufferByteWidth);
        }
    }

    private void FinalizeCapture(ID3D11DeviceContext* deviceContext)
    {
        ClearOwnStreamOutBindings(deviceContext);

        uint frameId = FrameSequence.TakeForPresent(out bool stepped);
        NoteDrawnCamera(frameId, CaptureBackdropCamera());

        // Bot: A frame with no step behind it isn't published: under the last frame's number it would replace the
        // pixels UE5 may be showing.
        // Bot: UE5 takes each frame's effects with its layer list and mirror, so they go out together or not at all.
        if (_mirror.Publish(deviceContext, frameId, stepped)) _publisher.Publish(deviceContext, frameId, _records, _appendOffset);
    }

    private void NoteDrawnCamera(uint frameId, bool backdropCamera)
    {
        if (_drawnCamera.HasBlock)
        {
            bool gameCameraSet = _publishedCameras.Find(frameId).GameCameraSet;
            _earlyCamera.NoteDrawn(_drawnCamera.Block, !backdropCamera && gameCameraSet);
        }
        _drawnCamera.Clear();
    }

    private bool CaptureBackdropCamera()
    {
        if (_camera.HasCameraThisFrame || !_backdropDepth.CapturedThisFrame) return false;
        if (!_backdropCamera.TryBuild(_backdropDepth.Current)) return false;

        _drawnCamera.CaptureBlock(_backdropCamera.Block);
        return true;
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
