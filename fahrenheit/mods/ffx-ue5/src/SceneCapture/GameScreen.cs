using Windows.Win32.Foundation;

using Fahrenheit;

namespace FfxUe5;

// The size of FFX's swap chain, read once per mirror frame. Only draws into a target of this size are part of the
// picture: the scene also renders into offscreen targets (character shadow maps at 4096x4096) with mirrored shaders.
internal sealed unsafe class GameScreen
{
    // Bot: DXGI_SWAP_CHAIN_DESC is 60 bytes on x86 and opens with BufferDesc.Width, BufferDesc.Height.
    private const int SwapChainDescSize = 64;

    private readonly FhLogger _logger;

    private nint _swapChain;
    private uint _readForFrame;
    private uint _width;
    private uint _height;

    public GameScreen(FhLogger logger) => _logger = logger;

    public void Bind(nint swapChain) => _swapChain = swapChain;

    public bool Shows(uint frameId, uint width, uint height)
    {
        if (_readForFrame != frameId)
        {
            _readForFrame = frameId;
            Read();
        }

        return width == _width && height == _height;
    }

    private void Read()
    {
        if (_swapChain == 0) return;

        byte* desc = stackalloc byte[SwapChainDescSize];
        HRESULT hr = FfxD3D11Calls.DXGI_IDXGISwapChain_GetDesc(_swapChain).fnptr!(_swapChain, desc);
        if (hr != HRESULT.S_OK)
        {
            _logger.Warning($"[game-screen] IDXGISwapChain::GetDesc failed ({hr}); the scene mirror keeps {_width}x{_height}");
            return;
        }

        _width  = ((uint*)desc)[0];
        _height = ((uint*)desc)[1];
    }
}
