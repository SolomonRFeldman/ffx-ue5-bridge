using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// The depth state a mirrored draw replays with. UE5 takes the mirror's depth as both coverage and distance, so a draw
// that tests depth without writing it (Besaid's sea) would leave no trace there; its replay writes depth too.
internal sealed unsafe class SceneMirrorDepthWrites
{
    private readonly FhLogger _logger;
    private readonly Dictionary<nint, nint> _replayStateByGameState = new();

    public SceneMirrorDepthWrites(FhLogger logger) => _logger = logger;

    // Bot: The game's own state wherever it already writes depth, or ignores it; null is D3D's default, which writes.
    public nint ReplayStateFor(ID3D11DeviceContext* deviceContext, nint gameState)
    {
        if (gameState == 0) return 0;
        if (_replayStateByGameState.TryGetValue(gameState, out nint cached)) return cached;

        nint replayState = SceneEffectClassifier.DepthUseOf(gameState) == SceneEffectClassifier.EffectDepthUse.TestsOnly
            ? CreateWritingVariant(deviceContext, gameState)
            : gameState;
        // Bot: Held so D3D can't recycle the address for a state of another desc while it keys the cache.
        FfxD3D11Calls.ComAddRef(gameState).fnptr!(gameState);
        _replayStateByGameState[gameState] = replayState;
        return replayState;
    }

    private nint CreateWritingVariant(ID3D11DeviceContext* deviceContext, nint gameState)
    {
        D3D11_DEPTH_STENCIL_DESC desc = default;
        FfxD3D11Calls.D3D11_ID3D11DepthStencilState_GetDesc(gameState).fnptr!(gameState, &desc);
        desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK.D3D11_DEPTH_WRITE_MASK_ALL;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);

        nint variant = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateDepthStencilState(device).fnptr!(device, &desc, &variant);
        FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);

        if (hr == HRESULT.S_OK && variant != 0) return variant;

        _logger.Warning($"[scene-mirror] could not make a depth-writing variant: 0x{(uint)hr:X8}");
        return gameState;
    }
}
