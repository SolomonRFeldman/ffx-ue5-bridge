using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Game thread. Tags what FFX records with the layer it draws: whenever Phyre reserves a command slot, the call
// FFX's frame recorder (FUN_00668930) made to get there names the layer (RecorderCalls), and so does each mesh draw
// (FUN_005b9a90), which writes its commands without one; the fade draw (FUN_00697490), Blendframe and FFX's copies
// into its held frames are told by themselves, wherever they run. Where the layer changes, records a FrameLayerMarkers
// marker.
internal sealed unsafe class FrameLayerTagger
{
    private const nint RendererPointerRva   = 0x8CB9D8;
    private const int  RendererInterface    = 0xD0;
    private const int  InterfaceCommandRing = 0x30;
    private const int  CommandSize          = 0x48;

    private const nint FrameRecorderRva  = 0x268930;
    private const int  FrameRecorderSize = 0x2800;
    private const byte CallOpcode        = 0xE8;

    // Bot: FUN_00697490 draws the colour at this+0x1238c (r, g, b, a floats) with the blend at this+0x1239c.
    private const int FadeColour = 0x1238C;
    private const int FadeBlend  = 0x1239C;

    // Bot: The battle swirl (singleton FUN_006d4de0); its glass call FUN_006d5680 first veils the frame in black at the
    // alpha at +8, with an alpha blend ("PaintColor"), then draws the shards.
    private const nint BrokenScreenPointerRva = 0x8CEC98;
    private const int  BrokenScreenVeilAlpha  = 0x08;

    // Bot: Blendframe (FUN_006c5410, on the FUN_006c5130 singleton) draws BaseTexture over the frame at the float
    // weight at +0x5c; FUN_006c5570 binds BaseTexture.
    private const int BlendWeight = 0x5C;

    // Bot: Blur's zoom pass (FUN_006c4290, on its own pass object) draws its trail over the frame: OutputScale floats
    // at +0x5c, the additive technique when +0x84 is 2, and the UvScaleBias it hands FUN_006c4730. Its shader raises
    // the trail's alpha to at least 0.85 before OutputScale scales it.
    private const int  BlurOutputScale      = 0x5C;
    private const int  BlurTechnique        = 0x84;
    private const int  BlurAdditive         = 2;
    private const float BlurAlphaFloor      = 0.85f;
    private const uint AdditiveBlend        = 0x10;

    // Bot: Brightness (FUN_00695440, on the targets) adds (setting - 50) / 100 to the frame's colour.
    private const float NeutralBrightness = 50.0f;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_RecordFrame(nint renderer);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate nint d_RingReserve(nint ring, int size);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate byte d_HasRoom(nint renderInterface, int dataBytes, int commands);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_RecordCallback(nint renderInterface, nint callback, nint argument);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_MeshDraw(nint renderInterface, nint mesh, nint materials, int arg3, int arg4);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_FadeQuadDraw(nint fade, nint pass, int arg2, nint arg3, int arg4);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_BlendFrameDraw(nint blendFrame, nint renderInterface, nint target);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_BlendFrameTextures(nint blendFrame, nint baseTexture, nint targetTexture);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_BlurZoom(nint zoom, nint trailTexture, nint target);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_BlurUvScaleBias(nint zoom, float scaleX, float scaleY, float biasX, float biasY);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate int d_FrameCopy(nint targets, nint renderInterface, nint sourceTexture, nint destination,
        byte arg4, int arg5, byte arg6);

    private readonly FhLogger _logger;
    private readonly CachedCall<d_RecordFrame>  _recordFrame  = CachedCall<d_RecordFrame>.InFfx(FrameRecorderRva);
    private readonly CachedCall<d_RingReserve>  _reserve      = CachedCall<d_RingReserve>.InFfx(0x213E10);
    private readonly CachedCall<d_HasRoom>        _hasRoom        = CachedCall<d_HasRoom>.InFfx(0x1B6A70);
    private readonly CachedCall<d_RecordCallback> _recordCallback = CachedCall<d_RecordCallback>.InFfx(0x1B5880);
    private readonly CachedCall<d_FadeQuadDraw> _fadeQuadDraw = CachedCall<d_FadeQuadDraw>.InFfx(0x297490);
    private readonly CachedCall<d_MeshDraw>     _meshDraw     = CachedCall<d_MeshDraw>.InFfx(0x1B9A90);
    private readonly CachedCall<d_BlendFrameDraw>     _blendFrameDraw     = CachedCall<d_BlendFrameDraw>.InFfx(0x2C5410);
    private readonly CachedCall<d_BlendFrameTextures> _blendFrameTextures = CachedCall<d_BlendFrameTextures>.InFfx(0x2C5570);
    private readonly CachedCall<d_FrameCopy>          _frameCopy          = CachedCall<d_FrameCopy>.InFfx(0x292C40);
    private readonly CachedCall<d_BlurZoom>           _blurZoom           = CachedCall<d_BlurZoom>.InFfx(0x2C4290);
    private readonly CachedCall<d_BlurUvScaleBias>    _blurUvScaleBias    = CachedCall<d_BlurUvScaleBias>.InFfx(0x2C4730);

    private readonly Dictionary<uint, FrameLayerKind> _kindByReturnAddress = new();

    private nint _imageBase;
    private nint _rendererSlot;
    private uint _recorderStart;
    private uint _recorderEnd;

    // Bot: While the recorder runs, the stack between a reserve and this address holds its call's return address.
    private nuint _recorderFrameTop;
    private int  _fadeDepth;
    private int  _lastMarker = -1;
    private bool _recordingMarker;
    private int  _droppedMarkers;

    // Bot: The marker the draws of a self-describing call carry while it runs, NoMarker outside one.
    private int  _callMarker = FrameLayerMarkers.NoMarker;
    // Bot: Blendframe draws over whatever base was bound last, and every bind site in FFX ends by binding rt+0x1232c
    // back (FUN_00653230, the recorder at 0x66a64f); the shot cross-fade draws without binding one.
    private HeldFrame _blendBase = HeldFrame.HeldA;
    private nint _zoomingBlur;
    private nint _zoomTrailTexture;

    public FrameLayerTagger(FhLogger logger) => _logger = logger;

    public void Install(FhModule owner)
    {
        _imageBase     = (nint)FhUtil.ptr_at<byte>(0);
        _rendererSlot  = _imageBase + RendererPointerRva;
        _recorderStart = (uint)(_imageBase + FrameRecorderRva);
        _recorderEnd   = _recorderStart + FrameRecorderSize;

        if (!_recordFrame.Hook(owner, h_record_frame))     _logger.Error("[frame-layers] frame recorder hook failed");
        if (!_reserve.Hook(owner, h_reserve))               _logger.Error("[frame-layers] command reserve hook failed");
        if (!_fadeQuadDraw.Hook(owner, h_fade_quad_draw))  _logger.Error("[frame-layers] fade draw hook failed");
        if (!_meshDraw.Hook(owner, h_mesh_draw))            _logger.Error("[frame-layers] mesh draw hook failed");
        if (!_blendFrameDraw.Hook(owner, h_blend_frame_draw))         _logger.Error("[frame-layers] Blendframe draw hook failed");
        if (!_blendFrameTextures.Hook(owner, h_blend_frame_textures)) _logger.Error("[frame-layers] Blendframe texture hook failed");
        if (!_frameCopy.Hook(owner, h_frame_copy))                    _logger.Error("[frame-layers] frame copy hook failed");
        if (!_blurZoom.Hook(owner, h_blur_zoom))                      _logger.Error("[frame-layers] Blur zoom hook failed");
        if (!_blurUvScaleBias.Hook(owner, h_blur_uv_scale_bias))      _logger.Error("[frame-layers] Blur UvScaleBias hook failed");
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private int h_record_frame(nint renderer)
    {
        int stackAnchor;
        _recorderFrameTop = (nuint)(&stackAnchor);
        try
        {
            return _recordFrame.Next(renderer);
        }
        finally
        {
            _recorderFrameTop = 0;
        }
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private nint h_reserve(nint ring, int size)
    {
        if (!_recordingMarker && _fadeDepth == 0 && ring == CommandRing())
            MarkKind(ring, KindOfCurrentCall(), size);

        return _reserve.Next(ring, size);
    }

    // Bot: FUN_005b9a90 writes its draw commands without the reserve hook, so it marks its layer on entry, before
    // FFX checks the ring for room.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_mesh_draw(nint renderInterface, nint mesh, nint materials, int arg3, int arg4)
    {
        nint ring = CommandRing();
        if (!_recordingMarker && _fadeDepth == 0 && ring != -1 && renderInterface + InterfaceCommandRing == ring)
            MarkKind(ring, KindOfCurrentCall(), CommandSize);

        _meshDraw.Next(renderInterface, mesh, materials, arg3, arg4);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private int h_fade_quad_draw(nint fade, nint pass, int arg2, nint arg3, int arg4)
    {
        float* colour = (float*)(fade + FadeColour);
        nint ring = CommandRing();
        if (_fadeDepth == 0 && colour[3] != 0.0f && ring != -1)
        {
            var quad = new LayerColour(colour[0], colour[1], colour[2], colour[3], *(uint*)(fade + FadeBlend));
            MarkLayer(ring, FrameLayerMarkers.EncodeWithPayload(FrameLayerKind.Fade, new LayerPayload(quad)), CommandSize);
        }

        _fadeDepth++;
        try
        {
            return _fadeQuadDraw.Next(fade, pass, arg2, arg3, arg4);
        }
        finally
        {
            _fadeDepth--;
            // Bot: The enclosing call's draws resume after the quad; the next reserve marks their layer again.
            _lastMarker = -1;
        }
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private int h_blend_frame_draw(nint blendFrame, nint renderInterface, nint target)
    {
        var weight  = new LayerColour(1.0f, 1.0f, 1.0f, *(float*)(blendFrame + BlendWeight), 0);
        var payload = new LayerPayload(
            weight, _blendBase, HeldFrame.Live, HeldFrameSampling.Whole);

        int outer = _callMarker;
        _callMarker = FrameLayerMarkers.EncodeWithPayload(FrameLayerKind.Blend, payload);
        try
        {
            return _blendFrameDraw.Next(blendFrame, renderInterface, target);
        }
        finally
        {
            _callMarker = outer;
        }
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_blend_frame_textures(nint blendFrame, nint baseTexture, nint targetTexture)
    {
        if (baseTexture != 0) _blendBase = FfxRenderTargets.OfTexture(FfxRenderTargets.Targets(), baseTexture);
        _blendFrameTextures.Next(blendFrame, baseTexture, targetTexture);
    }

    // Bot: Copies into a held frame are Hold layers, and a held frame copied over the frame is a Blend at full weight;
    // any other copy belongs to the call that made it.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private int h_frame_copy(nint targets, nint renderInterface, nint sourceTexture, nint destination,
        byte arg4, int arg5, byte arg6)
    {
        HeldFrame from = FfxRenderTargets.OfTexture(targets, sourceTexture);
        HeldFrame into = FfxRenderTargets.OfTarget(targets, destination);

        int marker;
        if (into is not (HeldFrame.None or HeldFrame.Live))
        {
            marker = FrameLayerMarkers.EncodeWithPayload(
                FrameLayerKind.Hold, new LayerPayload(default, from, into, HeldFrameSampling.Whole));
        }
        else if (into == HeldFrame.Live && from is not (HeldFrame.None or HeldFrame.Live))
        {
            var whole = new LayerColour(1.0f, 1.0f, 1.0f, 1.0f, 0);
            marker = FrameLayerMarkers.EncodeWithPayload(
                FrameLayerKind.Blend, new LayerPayload(whole, from, HeldFrame.Live, HeldFrameSampling.Whole));
        }
        else
        {
            return _frameCopy.Next(targets, renderInterface, sourceTexture, destination, arg4, arg5, arg6);
        }

        int outer = _callMarker;
        _callMarker = marker;
        try
        {
            return _frameCopy.Next(targets, renderInterface, sourceTexture, destination, arg4, arg5, arg6);
        }
        finally
        {
            _callMarker = outer;
        }
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private int h_blur_zoom(nint zoom, nint trailTexture, nint target)
    {
        int outer = _callMarker;
        _zoomingBlur      = zoom;
        _zoomTrailTexture = trailTexture;
        try
        {
            return _blurZoom.Next(zoom, trailTexture, target);
        }
        finally
        {
            _zoomingBlur      = 0;
            _zoomTrailTexture = 0;
            _callMarker       = outer;
        }
    }

    // Bot: The zoom pass hands its UvScaleBias over before it draws, so its layer is marked from here.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private int h_blur_uv_scale_bias(nint zoom, float scaleX, float scaleY, float biasX, float biasY)
    {
        if (_zoomingBlur != 0) _callMarker = FrameLayerMarkers.EncodeWithPayload(FrameLayerKind.Blend, BlurZoom(scaleX, scaleY, biasX, biasY));
        return _blurUvScaleBias.Next(zoom, scaleX, scaleY, biasX, biasY);
    }

    private LayerPayload BlurZoom(float scaleX, float scaleY, float biasX, float biasY)
    {
        float* outputScale = (float*)(_zoomingBlur + BlurOutputScale);
        uint blend = *(int*)(_zoomingBlur + BlurTechnique) == BlurAdditive ? AdditiveBlend : 0;
        var colour = new LayerColour(outputScale[0], outputScale[1], outputScale[2], outputScale[3], blend);

        return new LayerPayload(colour, FfxRenderTargets.OfTexture(FfxRenderTargets.Targets(), _zoomTrailTexture), HeldFrame.Live,
            new HeldFrameSampling(scaleX, scaleY, biasX, biasY, BlurAlphaFloor));
    }

    private nint CommandRing()
    {
        nint renderer = *(nint*)_rendererSlot;
        if (renderer == 0) return -1;
        nint renderInterface = *(nint*)(renderer + RendererInterface);
        return renderInterface == 0 ? -1 : renderInterface + InterfaceCommandRing;
    }

    // Bot: Walks down from the recorder's frame, so the first recorder return address met is the live call's. Deeper
    // slots can hold stale ones: a call the recorder made with more arguments pushed left its return address below
    // this call's, in what are now the callee's uninitialised locals.
    private FrameLayerKind KindOfCurrentCall()
    {
        if (_recorderFrameTop == 0) return FrameLayerKind.Overlay;

        int probe;
        for (nuint at = _recorderFrameTop - 4; at >= (nuint)(&probe); at -= 4)
        {
            uint returnAddress = *(uint*)at;
            if (returnAddress < _recorderStart + 5 || returnAddress >= _recorderEnd) continue;
            if (*(byte*)(returnAddress - 5) != CallOpcode) continue;

            return KindAfterCall(returnAddress);
        }

        return FrameLayerKind.Scene;
    }

    private FrameLayerKind KindAfterCall(uint returnAddress)
    {
        if (_kindByReturnAddress.TryGetValue(returnAddress, out FrameLayerKind kind)) return kind;

        uint callee = returnAddress + *(uint*)(returnAddress - 4);
        kind = RecorderCalls.KindOf((nint)callee - _imageBase);
        _kindByReturnAddress[returnAddress] = kind;
        return kind;
    }

    // Bot: A layer that carries a payload is marked once, as it opens; each encoding is a marker of its own.
    private void MarkKind(nint ring, FrameLayerKind kind, int followingSize)
    {
        if (_callMarker != FrameLayerMarkers.NoMarker)
        {
            MarkLayer(ring, _callMarker, followingSize);
            return;
        }

        if (kind == FrameLayerKind.Brightness && BrightnessLift() == 0.0f) kind = FrameLayerKind.None;

        if (!FrameLayerMarkers.CarriesPayload(kind))
        {
            MarkLayer(ring, FrameLayerMarkers.Encode(kind), followingSize);
            return;
        }

        if (_lastMarker != FrameLayerMarkers.NoMarker && FrameLayerMarkers.KindOf(_lastMarker) == kind) return;
        MarkLayer(ring, FrameLayerMarkers.EncodeWithPayload(kind, PayloadOf(kind)), followingSize);
    }

    private LayerPayload PayloadOf(FrameLayerKind kind)
    {
        if (kind == FrameLayerKind.Transition) return new LayerPayload(SwirlVeil());

        float lift = BrightnessLift();
        return new LayerPayload(new LayerColour(lift, lift, lift, 1.0f, 0));
    }

    private float BrightnessLift()
    {
        nint targets = FfxRenderTargets.Targets();
        return targets == 0 ? 0.0f : (FfxRenderTargets.Brightness(targets) - NeutralBrightness) / 100.0f;
    }

    private LayerColour SwirlVeil()
    {
        nint brokenScreen = *(nint*)(_imageBase + BrokenScreenPointerRva);
        float alpha = brokenScreen == 0 ? 0.0f : *(float*)(brokenScreen + BrokenScreenVeilAlpha);
        return new LayerColour(0.0f, 0.0f, 0.0f, alpha, 0);
    }

    private void MarkLayer(nint ring, int marker, int followingSize)
    {
        if (marker == _lastMarker) return;
        if (RecordMarker(ring - InterfaceCommandRing, marker, followingSize)) _lastMarker = marker;
    }

    // Bot: Has Phyre record the marker as a callback command. Phyre flushes a ring that is too full, so a marker is only
    // recorded where it and the command after it both fit.
    private bool RecordMarker(nint renderInterface, int marker, int followingSize)
    {
        int followingCommands = (followingSize + CommandSize - 1) / CommandSize;
        if (_hasRoom.Function(renderInterface, 0, 1 + followingCommands) == 0) return Dropped(marker);

        _recordingMarker = true;
        int error = _recordCallback.Function(renderInterface, FrameLayerMarkers.Callback, marker);
        _recordingMarker = false;
        return error == 0 || Dropped(marker);
    }

    private bool Dropped(int marker)
    {
        if (++_droppedMarkers % 100 == 1)
            _logger.Warning($"[frame-layers] no room in FFX's command ring for a layer marker ({marker:X}); {_droppedMarkers} dropped");
        return false;
    }
}
