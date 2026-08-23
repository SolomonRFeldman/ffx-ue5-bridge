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
    private const uint TopologyTriangleList  = 4;
    private const uint TopologyTriangleStrip = 5;

    private enum CaptureState { Idle, Capturing, AwaitingFinalize }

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
    private readonly SceneMaterialSlotCapture _materialSlots;
    private readonly ConstantBufferShadow _shadow;
    private readonly PipelineStateShadow _pipeline;
    private readonly SceneCaptureBuffers _buffers;
    private readonly MeshGeometryIdentity _geometryIdentity;
    private readonly SceneGeneration _sceneGeneration;
    private readonly MeshIdentityTracker _identity;
    private readonly StaticGeometryLedger _staticLedger;
    private readonly GeometryVerdictGate _verdictGate;
    private readonly SceneCameraCapture _camera;
    private readonly SceneDrawRecordBuilder _recordBuilder;
    private readonly BackdropDepthCapture _backdropDepth;
    private readonly SceneMirrorRenderer _mirror;
    private readonly SceneFramePublisher _publisher;
    private readonly CameraLatchChannel _cameraLatch;

    // Bot: Latched per scene: the first shadow of a scene can precede its first backdrop layer.
    private int _backdropSceneGeneration = -1;

    private readonly Dictionary<nint, byte[]> _bytecodeByVertexShader = new();

    private readonly List<SceneDrawRecord> _records = new();

    private ID3D11DeviceContext* _captureContext;

    private CaptureState _state = CaptureState.Idle;
    private uint _appendOffset;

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
        _camera = new SceneCameraCapture(_shadow);
        _pipeline = new PipelineStateShadow(logger);
        _buffers = new SceneCaptureBuffers(logger);
        _materialSlots = new SceneMaterialSlotCapture(
            _pipeline, _shadow, _materialParameters, _materialColourCapture, _materialProbe, _textureShare);
        _geometryIdentity = new MeshGeometryIdentity(logger);
        _sceneGeneration = new SceneGeneration(logger);
        _identity = new MeshIdentityTracker(logger, _geometryIdentity);
        _staticLedger = new StaticGeometryLedger(logger);
        _verdictGate = new GeometryVerdictGate(logger, _geometryIdentity);
        _shadow.ResourceWritten = _verdictGate.NoteWrite;
        _recordBuilder = new SceneDrawRecordBuilder(
            _pipeline, _blendClassifier, _cullClassifier, _mainResolver, _materialParameters,
            _materialSlots, _materialProbe, _textureShare, _geometryIdentity);
        _backdropDepth = new BackdropDepthCapture(_shadow);
        _mirror = new SceneMirrorRenderer(logger);
        _publisher = new SceneFramePublisher(
            _sharedBuffer, _buffers, _materialColourCapture, _camera, _staticLedger);
        _cameraLatch = new CameraLatchChannel(_shadow, logger);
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
        _blendClassifier.OnPixelShaderCreated(e);
        _mainResolver.OnPixelShaderCreated(e);
        _materialParameters.OnPixelShaderCreated(e);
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

        // Bot: A released scene takes its static region and identity with it: mesh and buffer
        // addresses recycle, so everything re-resolves from live observations.
        if (_sceneGeneration.Current != previousGeneration)
        {
            _staticLedger.Reset();
            _geometryIdentity.Reset();
            _verdictGate.Reset();
        }

        _verdictGate.OnFrame();
        _staticLedger.BeginFrame();
        FfxUiRooms.OnFrame(_sceneGeneration.Current);

        _sharedBuffer.SceneGeneration = _sceneGeneration.Current;
        _sharedBuffer.BackdropDepth = _backdropDepth.Current;
        _records.Clear();
        _capturedRangesThisFrame.Clear();
        _appendOffset  = 0;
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

        if (SceneMirrorRenderer.ShouldMirror(main))
        {
            if (ownGeometryShaderStillBound) ClearOwnStreamOutBindings(deviceContext);

            _geometryIdentity.NoteBoundVertexBuffer(_pipeline.VertexBuffer);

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
                deviceContext, indexCount, startIndexLocation, baseVertexLocation, pixelShader, main)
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

    // Bot: A backdrop layer's TEXCOORD1 is a 512x448 card-space position, not a world one, so it and
    // the shadow replayed over it are captured in clip space like an effect - hence main is needed
    // before the capture layout is chosen.
    private bool TryAppendDrawAndLeaveBindingsSet(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation,
        nint pixelShader, FfxMainShader main)
    {
        if (!TryGetStreamedVertexCount(_pipeline.PrimitiveTopology, indexCount, out uint vertexCount))
            return false;

        SceneDrawState state = SceneDrawState.From(_pipeline, pixelShader);
        if (state.VertexShader == 0) return false;

        // Bot: A UI room's prerendered layers are interface, replayed by the UI mirror.
        if (main == FfxMainShader.Prerendered && FfxUiRooms.UiScreenActive) return false;

        bool backdrop = main == FfxMainShader.Prerendered;
        if (backdrop) _backdropSceneGeneration = _sceneGeneration.Current;

        bool shadow = main == FfxMainShader.Chry0shadow
                   && _sceneGeneration.Current == _backdropSceneGeneration;

        // Bot: A suppressed identity stops being captured; the game still draws it natively.
        if (_geometryIdentity.IsSuppressed(_pipeline.VertexBuffer)) return false;

        // Bot: Settled: replay the record. The camera still comes from this draw's cb0 - a frame of
        // only settled draws must not freeze it.
        var settledKey = (_pipeline.VertexBuffer, startIndexLocation, indexCount, baseVertexLocation);
        if (!backdrop && !shadow && _staticLedger.TryGetSettled(settledKey, out SceneDrawRecord? settled))
        {
            _records.Add(settled with
            {
                MaterialSlot = _materialSlots.Recapture(deviceContext, state, settled, _records.Count),
            });
            CaptureCamera(deviceContext);
            return false;
        }

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return false;

        try
        {
            // Bot: Classified before the layout is chosen: an effect's position lives in a different
            // register, so the capture declaration depends on the answer.
            SceneEffectDraw effect = _effectClassifier.Classify(state, _pipeline.DepthStencilState);

            if (!effect.IsEffect && !backdrop && !shadow && _effectClassifier.IsEffectPixelShader(pixelShader))
                return false;

            bool clipSpaceCapture = effect.IsEffect || backdrop || shadow;

            _bytecodeByVertexShader.TryGetValue(state.VertexShader, out byte[]? bytecode);

            if (backdrop) _backdropDepth.CaptureFrom(_pipeline.PixelConstantBuffer, bytecode);

            SoCaptureKind captureKind = backdrop ? SoCaptureKind.Backdrop
                                       : shadow ? SoCaptureKind.Shadow
                                       : effect.IsEffect ? SoCaptureKind.Effect
                                       : SoCaptureKind.Scene;

            if (!_shaderCache.TryGetOrCreate(
                    device, state.VertexShader, bytecode ?? Array.Empty<byte>(),
                    captureKind, out SoCaptureLayout layout))
                return false;

            if (!_buffers.EnsureStreamOutBuffer(device)) return false;
            if (clipSpaceCapture && !_buffers.EnsureZeroBuffer(device)) return false;

            _geometryIdentity.NoteBoundVertexBuffer(_pipeline.VertexBuffer);

            // Bot: Effects never resolve to a PMesh and are never static; only scene draws take a verdict.
            bool staticGeometry = false;
            if (!clipSpaceCapture)
            {
                switch (_verdictGate.Decide(_pipeline.VertexBuffer))
                {
                    case GateDecision.CaptureStatic: staticGeometry = true; break;
                    case GateDecision.Hold:          return false;
                }
            }

            uint requiredBytes = vertexCount * CanonicalVertex.StrideBytes;
            const uint dynamicRegionEnd = SceneGeometrySharedBuffer.StaticVertexBase * CanonicalVertex.StrideBytes;

            uint appendAt = 0;
            if (staticGeometry && !_staticLedger.TryReserve(requiredBytes, out appendAt))
            {
                staticGeometry = false;
            }
            if (!staticGeometry)
            {
                appendAt = _appendOffset;
                if (appendAt + requiredBytes > dynamicRegionEnd) return false;
            }

            // Bot: The effect capture shader drops whole triangles, so its reserved tail goes
            // unwritten; the scene path's pass-through emits every vertex and needs no fill.
            if (clipSpaceCapture) _buffers.ZeroFillStreamRegion(deviceContext, appendAt, requiredBytes);

            // Bot: scene.ViewProjection is orthographic while a backdrop layer is being drawn.
            if (!backdrop && !shadow) CaptureCamera(deviceContext);

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext)
                .fnptr!(deviceContext, layout.GeometryShader, 0, 0);

            nint soTarget = (nint)_buffers.StreamOut;
            uint soOffset = appendAt;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_SOSetTargets(deviceContext)
                .fnptr!(deviceContext, 1, &soTarget, &soOffset);

            nint boundVertexBuffer = _pipeline.VertexBuffer;
            SceneBlendMode blendMode = _blendClassifier.Classify(state);

            if (!clipSpaceCapture)
            {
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
            }

            _records.Add(_recordBuilder.Build(
                device, deviceContext, state, effect, blendMode, layout.HasColor,
                vertexCount, appendAt, staticGeometry, _records.Count));

            if (staticGeometry) _staticLedger.Commit(settledKey, _records[^1], requiredBytes);
            else                _appendOffset += requiredBytes;

            _captureContext = deviceContext;
            return true;
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    public void FinalizeAtPresent()
    {
        if (_state != CaptureState.Capturing && _state != CaptureState.AwaitingFinalize) return;
        if (_captureContext == null) return;

        FinalizeCapture(_captureContext);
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

        _cameraLatch.PublishAtPresent();
        _mirror.Publish(deviceContext, _cameraLatch.CurrentFrameId);
        _publisher.Publish(deviceContext, _records, _appendOffset);
        _blendClassifier.EndFrame(_records.Count);
        _state = CaptureState.Idle;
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
