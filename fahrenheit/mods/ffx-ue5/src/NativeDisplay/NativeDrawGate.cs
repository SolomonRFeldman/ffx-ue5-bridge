using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: FFX doesn't display itself unless launched with FFX_UE5_NATIVE_DISPLAY=1: its window is hidden and never presented, and draws
// into targets only its window shows and draws of content UE5 replaced are dropped. Its draw hooks run inside RenderingHooksModule's, so the
// capture has decided before the draw reaches the driver. Effect captures keep drawing without targets: their stream
// output is the capture. With the display on nothing is hooked.
internal sealed unsafe class NativeDrawGate
{
    public const string LaunchFlag = "FFX_UE5_NATIVE_DISPLAY";

    private enum NativeDraw { Draw, Skip, StreamOutOnly }

    private readonly FhLogger _logger;
    private readonly PipelineStateShadow _pipeline;
    private readonly SoGeometryShaderCache _captureShaders;
    private readonly NativeOutputTracker _outputs = new();
    private readonly HiddenGameWindow _window = new();
    private readonly WindowlessPresenter _presenter;

    private bool _installed;
    private bool _suppressedPendingDraw;

    // Bot: Looked up once; see RenderingHooksModule.
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_DrawIndexed? _drawIndexedNext;
    private FfxD3D11Calls.d_D3D11_ID3D11DeviceContext_Draw?        _drawNext;

    public NativeDrawGate(FhLogger logger, PipelineStateShadow pipeline, SoGeometryShaderCache captureShaders)
    {
        _logger = logger;
        _pipeline = pipeline;
        _captureShaders = captureShaders;
        _presenter = new WindowlessPresenter(logger);
        DisplayHidden = Environment.GetEnvironmentVariable(LaunchFlag) != "1";
        _logger.Info($"[native-display] {(DisplayHidden ? "off" : "on")} ({LaunchFlag})");
    }

    public bool DisplayHidden { get; private set; }

    // Bot: At load, before FFX creates and shows its window.
    public void InstallAtLoad(FhModule owner)
    {
        if (!DisplayHidden || _window.Install(owner)) return;

        ShowFfxDisplay("Could not hook ShowWindow and SetWindowPos");
    }

    public void Install(FhModule owner, ID3D11DeviceContext* deviceContext, nint swapChain)
    {
        if (!DisplayHidden || _installed || deviceContext == null) return;
        _installed = true;

        if (!_presenter.Install(owner, swapChain))
        {
            ShowFfxDisplay("Could not take over FFX's Present");
            return;
        }

        if (!_pipeline.IsTracking)
        {
            _logger.Warning("[native-display] The pipeline state isn't tracked; FFX draws everything its window would show");
            return;
        }

        bool drawsHooked =
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext).hook(owner, h_draw_indexed)
         && FfxD3D11Calls.D3D11_ID3D11DeviceContext_Draw(deviceContext).hook(owner, h_draw);
        if (!drawsHooked) _logger.Warning("[native-display] Could not hook the draws; FFX draws everything its window would show");
    }

    // Bot: Render thread, from the DrawIndexed event. Replays raise the event too, and must not touch the game's draw.
    public void BeginDraw()
    {
        if (!MirrorDrawScope.IsBorrowed) _suppressedPendingDraw = false;
    }

    public void MarkSuppressed()
    {
        if (DisplayHidden && !MirrorDrawScope.IsBorrowed) _suppressedPendingDraw = true;
    }

    // Bot: Every texture UE5 receives a copy of.
    public void NoteSharedTexture(nint texture)
    {
        if (DisplayHidden) _outputs.NoteSharedRead(texture);
    }

    public void EndFrame()
    {
        if (DisplayHidden) _outputs.EndFrame();
    }

    private void ShowFfxDisplay(string reason)
    {
        DisplayHidden = false;
        _window.Reveal();
        _logger.Warning($"[native-display] {reason}; FFX shows its window and presents itself");
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_draw_indexed(
        ID3D11DeviceContext* deviceContext, uint indexCount, uint startIndexLocation, int baseVertexLocation)
    {
        bool suppressed = _suppressedPendingDraw && !MirrorDrawScope.IsBorrowed;
        if (suppressed) _suppressedPendingDraw = false;

        NativeDraw decision = Decide(suppressed);
        if (decision == NativeDraw.Skip) return;

        using var outputs = new OutputMergerScope(deviceContext, unbind: decision == NativeDraw.StreamOutOnly);
        (_drawIndexedNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_DrawIndexed(deviceContext)
            .chain_from(h_draw_indexed).fnptr!)(deviceContext, indexCount, startIndexLocation, baseVertexLocation);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private void h_draw(ID3D11DeviceContext* deviceContext, uint vertexCount, uint startVertexLocation)
    {
        NativeDraw decision = Decide(suppressed: false);
        if (decision == NativeDraw.Skip) return;

        using var outputs = new OutputMergerScope(deviceContext, unbind: decision == NativeDraw.StreamOutOnly);
        (_drawNext ??= FfxD3D11Calls.D3D11_ID3D11DeviceContext_Draw(deviceContext)
            .chain_from(h_draw).fnptr!)(deviceContext, vertexCount, startVertexLocation);
    }

    private NativeDraw Decide(bool suppressed)
    {
        nint[] samples = _pipeline.PixelShaderResources;

        if (MirrorDrawScope.IsBorrowed)
        {
            _outputs.NoteReplayRead(samples);
            return NativeDraw.Draw;
        }

        bool unread = _outputs.IsUnread(_pipeline.RenderTargetView, _pipeline.DepthStencilView, samples);
        if (!(unread || suppressed)) return NativeDraw.Draw;

        bool captured = _pipeline.GeometryShader != 0 && _captureShaders.IsOwnGeometryShader(_pipeline.GeometryShader);
        return captured ? NativeDraw.StreamOutOnly : NativeDraw.Skip;
    }

    // Bot: Unbinds the colour and depth targets for one draw and puts the game's back.
    private readonly ref struct OutputMergerScope
    {
        private readonly ID3D11DeviceContext* _deviceContext;
        private readonly ID3D11RenderTargetView* _renderTargetView;
        private readonly ID3D11DepthStencilView* _depthStencilView;
        private readonly bool _unbound;

        public OutputMergerScope(ID3D11DeviceContext* deviceContext, bool unbind)
        {
            _deviceContext = deviceContext;
            _unbound = unbind;
            if (!unbind) return;

            ID3D11RenderTargetView* renderTargetView = null;
            ID3D11DepthStencilView* depthStencilView = null;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetRenderTargets(deviceContext)
                .fnptr!(deviceContext, 1, &renderTargetView, &depthStencilView);
            _renderTargetView = renderTargetView;
            _depthStencilView = depthStencilView;

            FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(deviceContext).fnptr!(deviceContext, 0, null, null);
        }

        public void Dispose()
        {
            if (!_unbound) return;

            ID3D11RenderTargetView* renderTargetView = _renderTargetView;
            FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(_deviceContext)
                .fnptr!(_deviceContext, 1, &renderTargetView, _depthStencilView);

            if (_renderTargetView != null) FfxD3D11Calls.ComRelease((nint)_renderTargetView).fnptr!((nint)_renderTargetView);
            if (_depthStencilView != null) FfxD3D11Calls.ComRelease((nint)_depthStencilView).fnptr!((nint)_depthStencilView);
        }
    }
}
