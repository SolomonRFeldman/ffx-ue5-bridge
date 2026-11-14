using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;

using Fahrenheit;

namespace FfxUe5;

// Bot: Replaces FFX's Present with one of an 8x8 swap chain bound to no window. The driver needs a real Present as its
// frame boundary: without one it stops recycling the memory FFX's constant-buffer rewrites use (375 rewrites of one
// buffer per frame in the pause menu) and every upload blocks. Nothing is displayed or copied, and its vsync wait paces
// FFX's render loop as FFX's own Present did.
internal sealed unsafe class WindowlessPresenter
{
    private static readonly Guid IID_IDXGIFactory2 = new("50c83a1c-e072-4c48-87b0-3630fa36a6d0");
    private static readonly Guid IID_IUnknown      = new("00000000-0000-0000-c000-000000000046");

    // Bot: IDXGIObject::GetParent, IDXGIDeviceSubObject::GetDevice, IDXGISwapChain::Present,
    // IDXGIFactory2::CreateSwapChainForComposition.
    private const int GetParentSlot                     = 6;
    private const int GetDeviceSlot                     = 7;
    private const int PresentSlot                       = 8;
    private const int CreateSwapChainForCompositionSlot = 24;

    private const uint Format           = 87;   // Bot: DXGI_FORMAT_B8G8R8A8_UNORM
    private const uint RenderTargetUse  = 0x20; // Bot: DXGI_USAGE_RENDER_TARGET_OUTPUT
    private const uint FlipSequential   = 3;
    private const uint AlphaIgnored     = 3;

    [StructLayout(LayoutKind.Sequential)]
    private struct SwapChainDesc1
    {
        public uint Width, Height, Format, Stereo, SampleCount, SampleQuality, BufferUsage, BufferCount;
        public uint Scaling, SwapEffect, AlphaMode, Flags;
    }

    private const int FailedPresentWarningInterval = 300;
    private const uint VsyncInterval = 1;

    private readonly FhLogger _logger;

    private nint _frameBoundary;
    private bool _sharesFfxPresent;
    private int _failedPresents;

    // Bot: Looked up once; see RenderingHooksModule.
    private FfxD3D11Calls.d_DXGI_IDXGISwapChain_Present? _presentNext;

    public WindowlessPresenter(FhLogger logger) => _logger = logger;

    public bool Install(FhModule owner, nint swapChain)
    {
        if (!CreateFrameBoundary(swapChain)) return false;
        if (FfxD3D11Calls.DXGI_IDXGISwapChain_Present(swapChain).hook(owner, h_present)) return true;

        FfxD3D11Calls.ComRelease(_frameBoundary).fnptr!(_frameBoundary);
        _frameBoundary = 0;
        return false;
    }

    private bool CreateFrameBoundary(nint swapChain)
    {
        nint* swapChainVtable = *(nint**)swapChain;
        nint factory = 0, device = 0;
        try
        {
            Guid factoryIid = IID_IDXGIFactory2, deviceIid = IID_IUnknown;
            int hr = ((delegate* unmanaged[Stdcall]<nint, Guid*, nint*, int>)swapChainVtable[GetParentSlot])(swapChain, &factoryIid, &factory);
            if (hr >= 0) hr = ((delegate* unmanaged[Stdcall]<nint, Guid*, nint*, int>)swapChainVtable[GetDeviceSlot])(swapChain, &deviceIid, &device);
            if (hr < 0)
            {
                _logger.Warning($"[native-display] No factory or device for the frame-boundary swap chain (0x{(uint)hr:X8})");
                return false;
            }

            SwapChainDesc1 desc = new()
            {
                Width = 8, Height = 8, Format = Format, SampleCount = 1, BufferUsage = RenderTargetUse, BufferCount = 2,
                SwapEffect = FlipSequential, AlphaMode = AlphaIgnored,
            };
            nint created = 0;
            hr = ((delegate* unmanaged[Stdcall]<nint, nint, SwapChainDesc1*, nint, nint*, int>)(*(nint**)factory)[CreateSwapChainForCompositionSlot])
                (factory, device, &desc, 0, &created);
            if (hr < 0 || created == 0)
            {
                _logger.Warning($"[native-display] CreateSwapChainForComposition failed: 0x{(uint)hr:X8}");
                return false;
            }

            _frameBoundary = created;
            _sharesFfxPresent = (*(nint**)created)[PresentSlot] == swapChainVtable[PresentSlot];
            return true;
        }
        finally
        {
            if (factory != 0) FfxD3D11Calls.ComRelease(factory).fnptr!(factory);
            if (device != 0) FfxD3D11Calls.ComRelease(device).fnptr!(device);
        }
    }

    // Bot: Runs inside RenderingHooksModule's Present, so the PresentCalled event (the capture's frame end) still fires. The
    // frame-boundary Present goes straight to DXGI's own when both swap chains share it, past every hook.
    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private HRESULT h_present(nint swapChain, uint syncInterval, uint flags)
    {
        HRESULT result = _sharesFfxPresent
            ? (_presentNext ??= FfxD3D11Calls.DXGI_IDXGISwapChain_Present(swapChain).chain_from(h_present).fnptr!)(_frameBoundary, VsyncInterval, 0)
            : (HRESULT)((delegate* unmanaged[Stdcall]<nint, uint, uint, int>)(*(nint**)_frameBoundary)[PresentSlot])(_frameBoundary, VsyncInterval, 0);

        if (!result.Failed) return HRESULT.S_OK;

        if (_failedPresents++ % FailedPresentWarningInterval == 0)
            _logger.Warning($"[native-display] Frame-boundary Present failed: 0x{(uint)result.Value:X8} ({_failedPresents} so far)");
        return result;
    }
}
