using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Replays a vanilla draw into the mirror layer while leaving the game's own render untouched: the
// game still issues the draw itself once Fahrenheit chains past this event. The layer is what UE5
// displays, so a draw left unreplayed is a draw the player never sees.
internal sealed unsafe class SceneMirrorRenderer
{
    private readonly FhLogger _logger;
    private readonly SceneMirrorTarget _target;
    private readonly SceneMirrorDepthWrites _depthWrites;
    private readonly GameClearColours _clearColours;
    private readonly CoverageBlendStateCache _transparentBlendStates;
    private readonly SceneMirrorRefraction _refraction;
    private readonly SolidPixelConstants _solidPixels;
    private readonly MaterialFade _materialFade;
    private readonly Dictionary<nint, TargetBlend> _targetBlendByBlendState = new();
    private readonly Dictionary<nint, nint> _unblendedByBlendState = new();

    private const byte AllChannels    = 0x0F;
    private const byte ColourChannels = 0x07;
    private const byte AlphaChannel   = 0x08;

    private ID3D11BlendState* _erasesAlpha;
    private bool _isReplaying;
    private int _framesDrawnForAnother;

    public SceneMirrorRenderer(FhLogger logger, GameClearColours clearColours, SolidPixelConstants solidPixels, MaterialFade materialFade)
    {
        _logger = logger;
        _target = new SceneMirrorTarget(logger);
        _depthWrites = new SceneMirrorDepthWrites(logger);
        _clearColours = clearColours;
        _solidPixels = solidPixels;
        _materialFade = materialFade;
        _transparentBlendStates = new CoverageBlendStateCache(logger, additiveKeepsCoverage: true);
        _refraction = new SceneMirrorRefraction(logger);
    }

    public bool IsReplaying => _isReplaying;

    public static bool ShouldMirror(FfxMainShader main) => main switch
    {
        FfxMainShader.ChrLit      => true,
        FfxMainShader.DefaultLit  => true,
        FfxMainShader.Water       => true,
        FfxMainShader.Ice         => true,
        FfxMainShader.UvAnimation => true,
        FfxMainShader.Prerendered => true,
        FfxMainShader.Chry0shadow => true,
        _                         => false,
    };

    public void Replay(
        ID3D11DeviceContext* deviceContext, nint gameRenderTargetView,
        nint gameDepthStencilState, uint stencilRef, nint pixelShader, bool isPainting, bool drawsOwnSurface, bool refracts,
        uint indexCount, uint startIndexLocation, int baseVertexLocation)
    {
        if (!MirrorFrame.TryGetFrame(out uint frameId)) return;
        if (!TryGetTargetSize(gameRenderTargetView, out uint width, out uint height)) return;
        if (!MirrorFrame.IsScreenSized(width, height)) return;
        if (!_target.EnsureCreated(deviceContext, width, height)) return;
        if (!_target.BeginReplay(deviceContext, frameId, _clearColours.Of(gameRenderTargetView))) return;

        var draw = new MirroredDraw(DrawKind.Indexed, indexCount, startIndexLocation, baseVertexLocation);

        _isReplaying = true;
        try
        {
            using var borrowed = MirrorDrawScope.Capture(deviceContext);
            drawsOwnSurface &= TargetBlendOf(borrowed.GameBlendState).WritesColour;
            if (refracts)
            {
                ReplayRefraction(deviceContext, borrowed, frameId, width, height, gameDepthStencilState, stencilRef,
                    drawsOwnSurface, draw);
            }
            else if (IsTransparent(borrowed.GameBlendState))
            {
                ReplayTransparent(
                    deviceContext, borrowed, gameDepthStencilState, stencilRef, pixelShader, isPainting, drawsOwnSurface, draw);
            }
            else
            {
                ReplayOpaque(deviceContext, borrowed, gameDepthStencilState, stencilRef, drawsOwnSurface, draw);
            }
            SetDepthStencilState(deviceContext, gameDepthStencilState, stencilRef);
        }
        finally
        {
            _isReplaying = false;
        }
    }

    // Bot: FFX draws its scene's opaque draws first and its blended ones after them, then its transparent pass; a painted
    // room's blended layers come before its opaque characters.
    private bool IsTransparent(ID3D11BlendState* gameBlendState) =>
        FrameLayerMarkers.CurrentKind == FrameLayerKind.Transparent || Blends(gameBlendState);

    private bool Blends(ID3D11BlendState* blendState) => TargetBlendOf(blendState).Dest != D3D11_BLEND.D3D11_BLEND_ZERO;

    // Bot: What a draw does to its target. Dest is what it keeps of it: zero for one that replaces it, as an unblended one
    // does. One that writes no colour is no surface: Besaid's sea first writes only alpha, a mask its refraction reads.
    private readonly record struct TargetBlend(D3D11_BLEND Dest, bool WritesColour);

    private TargetBlend TargetBlendOf(ID3D11BlendState* blendState)
    {
        if (blendState == null) return new TargetBlend(D3D11_BLEND.D3D11_BLEND_ZERO, WritesColour: true);
        if (_targetBlendByBlendState.TryGetValue((nint)blendState, out TargetBlend targetBlend)) return targetBlend;

        D3D11_BLEND_DESC desc = default;
        FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc((nint)blendState).fnptr!((nint)blendState, &desc);
        D3D11_RENDER_TARGET_BLEND_DESC rt0 = desc.RenderTarget.AsSpan()[0];
        targetBlend = new TargetBlend(
            rt0.BlendEnable ? rt0.DestBlend : D3D11_BLEND.D3D11_BLEND_ZERO,
            WritesColour: (rt0.RenderTargetWriteMask & ColourChannels) != 0);

        // Bot: Held so D3D can't recycle the address for a state of another desc while it keys the cache.
        FfxD3D11Calls.ComAddRef((nint)blendState).fnptr!((nint)blendState);
        _targetBlendByBlendState[(nint)blendState] = targetBlend;
        return targetBlend;
    }

    private void ReplayOpaque(
        ID3D11DeviceContext* deviceContext, in MirrorDrawScope borrowed, nint gameDepthStencilState, uint stencilRef,
        bool drawsOwnSurface, in MirroredDraw draw)
    {
        borrowed.BindMirror(_target.RenderTargetView, _target.DepthStencilView, null);
        nint depthState = drawsOwnSurface ? _depthWrites.ReplayStateFor(deviceContext, gameDepthStencilState) : gameDepthStencilState;
        SetDepthStencilState(deviceContext, depthState, stencilRef);
        Issue(deviceContext, draw);

        if (!_target.TransparentBegun) return;
        borrowed.BindMirror(null, _target.OpaqueDepthStencilView, null);
        Issue(deviceContext, draw);
    }

    // Bot: Into the scene as FFX draws it, for where UE5 shows FFX's own surfaces; then the same way against the layers'
    // own depth into the transparent colour, accumulating coverage for UE5 to lay it over its own.
    private void ReplayTransparent(
        ID3D11DeviceContext* deviceContext, in MirrorDrawScope borrowed, nint gameDepthStencilState, uint stencilRef,
        nint pixelShader, bool isPainting, bool drawsOwnSurface, in MirroredDraw draw)
    {
        _target.BeginTransparent(deviceContext);

        borrowed.BindMirror(_target.RenderTargetView, _target.DepthStencilView, null);
        SetDepthStencilState(deviceContext, gameDepthStencilState, stencilRef);
        Issue(deviceContext, draw);

        ID3D11Device* device = DeviceOf(deviceContext);
        bool fades = drawsOwnSurface && _materialFade.IsFading(pixelShader);
        if (fades) MarkFading(deviceContext, device, borrowed, gameDepthStencilState, stencilRef, draw);

        borrowed.BindMirror(_target.TransparentRenderTargetView, _target.LayerDepthStencilView,
            _transparentBlendStates.GetOrCreate(device, borrowed.GameBlendState));
        Issue(deviceContext, draw);

        if (drawsOwnSurface)
        {
            if (!fades)
            {
                ReplaySolidPixels(
                    deviceContext, device, borrowed, gameDepthStencilState, stencilRef, pixelShader, isPainting, draw);
            }
            ReplayTransparentSurface(deviceContext, borrowed, gameDepthStencilState, stencilRef, draw);
        }
        FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
    }

    // Bot: Where FFX has nothing behind something it fades, its scene holds that over the clear colour, so UE5 is
    // told to lay the layer over its own surfaces there instead. The mark is no alpha in the water over white, whose alpha
    // is 1 everywhere else.
    private void MarkFading(
        ID3D11DeviceContext* deviceContext, ID3D11Device* device, in MirrorDrawScope borrowed, nint gameDepthStencilState,
        uint stencilRef, in MirroredDraw draw)
    {
        if (!EnsureErasesAlpha(device)) return;

        borrowed.BindMirror(_target.WaterOverWhiteRenderTargetView, _target.LayerDepthStencilView, _erasesAlpha);
        SetDepthStencilState(deviceContext, _depthWrites.TestOnlyStateFor(deviceContext, gameDepthStencilState), stencilRef);
        Issue(deviceContext, draw);
        SetDepthStencilState(deviceContext, gameDepthStencilState, stencilRef);
    }

    private bool EnsureErasesAlpha(ID3D11Device* device)
    {
        if (_erasesAlpha != null) return true;

        D3D11_BLEND_DESC desc = default;
        desc.RenderTarget.AsSpan()[0] = new D3D11_RENDER_TARGET_BLEND_DESC
        {
            BlendEnable           = true,
            SrcBlend              = D3D11_BLEND.D3D11_BLEND_ZERO,
            DestBlend             = D3D11_BLEND.D3D11_BLEND_ONE,
            BlendOp               = D3D11_BLEND_OP.D3D11_BLEND_OP_ADD,
            SrcBlendAlpha         = D3D11_BLEND.D3D11_BLEND_ZERO,
            DestBlendAlpha        = D3D11_BLEND.D3D11_BLEND_ZERO,
            BlendOpAlpha          = D3D11_BLEND_OP.D3D11_BLEND_OP_ADD,
            RenderTargetWriteMask = AlphaChannel,
        };
        nint created = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBlendState(device).fnptr!(device, &desc, &created);
        if (hr != HRESULT.S_OK || created == 0)
        {
            _logger.Warning($"[scene-mirror] could not make the fade mark's blend state: 0x{(uint)hr:X8}");
            return false;
        }

        _erasesAlpha = (ID3D11BlendState*)created;
        return true;
    }

    // Bot: FFX blends whole characters, weapons and plants for the sake of their soft edges. Where such a draw is solid it
    // is an opaque surface like any other, so it goes into the opaque depth, and only its faded pixels are left as a layer.
    // A room's painting is solid throughout, as FFX's own depth has it.
    private void ReplaySolidPixels(
        ID3D11DeviceContext* deviceContext, ID3D11Device* device, in MirrorDrawScope borrowed, nint gameDepthStencilState,
        uint stencilRef, nint pixelShader, bool isPainting, in MirroredDraw draw)
    {
        if (SceneEffectClassifier.DepthUseOf(gameDepthStencilState) != SceneEffectClassifier.EffectDepthUse.Writes) return;

        D3D11_BLEND destBlend = TargetBlendOf(borrowed.GameBlendState).Dest;
        bool replacesTarget = destBlend == D3D11_BLEND.D3D11_BLEND_ZERO;
        if (!replacesTarget && destBlend != D3D11_BLEND.D3D11_BLEND_INV_SRC_ALPHA) return;

        bool solidThroughout = replacesTarget || isPainting;
        if (!solidThroughout && !_solidPixels.TryBind(deviceContext, device, pixelShader)) return;

        borrowed.BindMirror(null, _target.OpaqueDepthStencilView, null);
        SetDepthStencilState(deviceContext, gameDepthStencilState, stencilRef);
        Issue(deviceContext, draw);

        if (!solidThroughout) _solidPixels.Restore(deviceContext);
    }

    // Bot: FFX's refraction water writes an opaque pixel: its own colour mixed with FFX's copy of its frame by how much of
    // that shows through. Mixed with the mirror's scene instead it goes into the scene as FFX draws it; mixed with black
    // and with white it leaves its own colour and how much of whatever lies behind it shows through, for UE5's surfaces.
    private void ReplayRefraction(
        ID3D11DeviceContext* deviceContext, in MirrorDrawScope borrowed, uint frameId, uint width, uint height,
        nint gameDepthStencilState, uint stencilRef, bool drawsOwnSurface, in MirroredDraw draw)
    {
        ID3D11Device* device = DeviceOf(deviceContext);
        try
        {
            if (!_refraction.EnsureCreated(deviceContext, device, width, height)) return;

            _target.BeginTransparent(deviceContext);
            _refraction.CopyScene(deviceContext, frameId, _target.ColourTexture);

            nint gameRefractionSource = RefractionSource(deviceContext);
            try
            {
                SetRefractionSource(deviceContext, _refraction.SceneView);
                borrowed.BindMirror(_target.RenderTargetView, _target.DepthStencilView, null);
                SetDepthStencilState(deviceContext, gameDepthStencilState, stencilRef);
                Issue(deviceContext, draw);

                ID3D11BlendState* unblended = Unblended(device, borrowed.GameBlendState);
                SetRefractionSource(deviceContext, _refraction.BlackView);
                borrowed.BindMirror(_target.WaterOverBlackRenderTargetView, _target.LayerDepthStencilView, unblended);
                SetDepthStencilState(deviceContext, _depthWrites.TestOnlyStateFor(deviceContext, gameDepthStencilState), stencilRef);
                Issue(deviceContext, draw);

                SetRefractionSource(deviceContext, _refraction.WhiteView);
                borrowed.BindMirror(_target.WaterOverWhiteRenderTargetView, _target.LayerDepthStencilView, unblended);
                SetDepthStencilState(deviceContext, gameDepthStencilState, stencilRef);
                Issue(deviceContext, draw);
            }
            finally
            {
                SetRefractionSource(deviceContext, gameRefractionSource);
                if (gameRefractionSource != 0) FfxD3D11Calls.ComRelease(gameRefractionSource).fnptr!(gameRefractionSource);
            }
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }

        if (drawsOwnSurface) ReplayTransparentSurface(deviceContext, borrowed, gameDepthStencilState, stencilRef, draw);
    }

    // Bot: The same draw, colourless, records the nearest transparent surface in the transparent depth.
    private void ReplayTransparentSurface(
        ID3D11DeviceContext* deviceContext, in MirrorDrawScope borrowed, nint gameDepthStencilState, uint stencilRef,
        in MirroredDraw draw)
    {
        borrowed.BindMirror(null, _target.TransparentDepthStencilView, null);
        SetDepthStencilState(deviceContext, _depthWrites.ReplayStateFor(deviceContext, gameDepthStencilState), stencilRef);
        Issue(deviceContext, draw);
    }

    // Bot: FFX's water samples its copy of the frame at t0.
    private static nint RefractionSource(ID3D11DeviceContext* deviceContext)
    {
        nint view = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetShaderResources(deviceContext).fnptr!(deviceContext, 0, 1, &view);
        return view;
    }

    private static void SetRefractionSource(ID3D11DeviceContext* deviceContext, nint view) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSSetShaderResources(deviceContext).fnptr!(deviceContext, 0, 1, &view);

    // Bot: The game's state with blending off, keeping which colours it writes. Alpha is always written: the water's
    // opaque 1 there is what marks where it covers.
    private ID3D11BlendState* Unblended(ID3D11Device* device, ID3D11BlendState* gameBlendState)
    {
        if (_unblendedByBlendState.TryGetValue((nint)gameBlendState, out nint cached)) return (ID3D11BlendState*)cached;

        D3D11_BLEND_DESC desc = default;
        byte writeMask = AllChannels;
        if (gameBlendState != null)
        {
            FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc((nint)gameBlendState).fnptr!((nint)gameBlendState, &desc);
            FfxD3D11Calls.ComAddRef((nint)gameBlendState).fnptr!((nint)gameBlendState);
            writeMask = desc.RenderTarget.AsSpan()[0].RenderTargetWriteMask;
        }
        desc.AlphaToCoverageEnable  = false;
        desc.IndependentBlendEnable = false;
        ref D3D11_RENDER_TARGET_BLEND_DESC rt0 = ref desc.RenderTarget.AsSpan()[0];
        rt0.BlendEnable           = false;
        rt0.RenderTargetWriteMask = writeMask == 0 ? (byte)0 : (byte)(writeMask | AlphaChannel);

        nint variant = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBlendState(device).fnptr!(device, &desc, &variant);
        if (hr != HRESULT.S_OK || variant == 0)
        {
            _logger.Warning($"[scene-mirror] could not make an unblended state: 0x{(uint)hr:X8}");
            variant = (nint)gameBlendState;
        }
        _unblendedByBlendState[(nint)gameBlendState] = variant;
        return (ID3D11BlendState*)variant;
    }

    private static void Issue(ID3D11DeviceContext* deviceContext, in MirroredDraw draw) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
            .fnptr!(deviceContext, draw.Count, draw.Start, draw.BaseVertex);

    private static ID3D11Device* DeviceOf(ID3D11DeviceContext* deviceContext)
    {
        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        return device;
    }

    public void Publish(ID3D11DeviceContext* deviceContext, uint frameId, bool stepped)
    {
        MirrorFrameEnd end = MirrorFrame.Close(deviceContext, frameId, stepped);
        if (end == MirrorFrameEnd.DrawnForAnotherFrame && ++_framesDrawnForAnother % 30 == 1)
        {
            _logger.Warning(
                $"[scene-mirror] frame {frameId} was drawn under another frame's number; not published ({_framesDrawnForAnother} so far)");
        }
    }

    private static void SetDepthStencilState(ID3D11DeviceContext* deviceContext, nint depthStencilState, uint stencilRef) =>
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetDepthStencilState(deviceContext)
            .fnptr!(deviceContext, depthStencilState, stencilRef);

    private static bool TryGetTargetSize(nint renderTargetView, out uint width, out uint height)
    {
        width  = 0;
        height = 0;
        if (!ViewedTexture.TryDescribe(renderTargetView, out D3D11_TEXTURE2D_DESC desc)) return false;

        width  = desc.Width;
        height = desc.Height;
        return width > 0 && height > 0;
    }
}
