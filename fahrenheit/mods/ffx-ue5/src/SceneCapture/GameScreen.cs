using Windows.Win32.Foundation;

using Fahrenheit;

namespace FfxUe5;

// Bot: The size of FFX's swap chain, which FFX keeps at its window's size between frames.
internal sealed unsafe class GameScreen
{
    // Bot: DXGI_SWAP_CHAIN_DESC is 60 bytes on x86 and opens with BufferDesc.Width, BufferDesc.Height.
    private const int SwapChainDescSize = 64;

    private readonly FhLogger _logger;

    private nint _swapChain;

    public GameScreen(FhLogger logger) => _logger = logger;

    public uint Width  { get; private set; }
    public uint Height { get; private set; }

    // Bot: Counts size changes, so UE5 reopens a mirror texture remade at a size it went back to.
    public ushort Generation { get; private set; }

    public void Bind(nint swapChain) => _swapChain = swapChain;

    public void Read()
    {
        if (_swapChain == 0) return;

        byte* desc = stackalloc byte[SwapChainDescSize];
        HRESULT hr = FfxD3D11Calls.DXGI_IDXGISwapChain_GetDesc(_swapChain).fnptr!(_swapChain, desc);
        if (hr != HRESULT.S_OK)
        {
            _logger.Warning($"[game-screen] IDXGISwapChain::GetDesc failed ({hr}); the mirror keeps {Width}x{Height}");
            return;
        }

        uint width  = ((uint*)desc)[0];
        uint height = ((uint*)desc)[1];
        if (width == Width && height == Height) return;

        Width  = width;
        Height = height;
        Generation++;
    }
}
