using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: The depth state a mirrored draw replays with. UE5 takes the mirror's depth as both coverage and distance, so a
// draw that tests depth without writing it (Besaid's sea) would leave no trace there; its replay writes depth too.
internal sealed unsafe class SceneMirrorDepthWrites
{
    private readonly FhLogger _logger;
    private readonly Dictionary<nint, nint> _replayStateByGameState = new();
    private readonly Dictionary<nint, nint> _testOnlyStateByGameState = new();
    private readonly Dictionary<nint, nint> _nearestOnlyStateByGameState = new();

    public SceneMirrorDepthWrites(FhLogger logger) => _logger = logger;

    // Bot: The game's own state wherever it already writes depth, or ignores it; null is D3D's default, which writes.
    public nint ReplayStateFor(ID3D11DeviceContext* deviceContext, nint gameState)
    {
        if (gameState == 0) return 0;
        if (_replayStateByGameState.TryGetValue(gameState, out nint cached)) return cached;

        nint replayState = gameState;
        if (SceneEffectClassifier.DepthUseOf(gameState) == SceneEffectClassifier.EffectDepthUse.TestsOnly)
        {
            D3D11_DEPTH_STENCIL_DESC desc = DescOf(gameState);
            desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK.D3D11_DEPTH_WRITE_MASK_ALL;
            replayState = CreateVariant(deviceContext, desc, gameState);
        }
        Keep(gameState);
        _replayStateByGameState[gameState] = replayState;
        return replayState;
    }

    // Bot: The game's state with depth writes off, for a replay of a draw that is replayed again after it: the later
    // replay would fail the test against the depth this one wrote.
    public nint TestOnlyStateFor(ID3D11DeviceContext* deviceContext, nint gameState)
    {
        if (_testOnlyStateByGameState.TryGetValue(gameState, out nint cached)) return cached;

        D3D11_DEPTH_STENCIL_DESC desc = gameState != 0 ? DescOf(gameState) : DefaultDesc();
        nint testOnlyState = gameState;
        if (desc.DepthWriteMask != D3D11_DEPTH_WRITE_MASK.D3D11_DEPTH_WRITE_MASK_ZERO)
        {
            desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK.D3D11_DEPTH_WRITE_MASK_ZERO;
            testOnlyState = CreateVariant(deviceContext, desc, gameState);
        }
        Keep(gameState);
        _testOnlyStateByGameState[gameState] = testOnlyState;
        return testOnlyState;
    }

    // Bot: For a draw issued again against the depth it has just written: only its nearest pixels pass, and it writes none.
    public nint NearestOnlyStateFor(ID3D11DeviceContext* deviceContext, nint gameState)
    {
        if (_nearestOnlyStateByGameState.TryGetValue(gameState, out nint cached)) return cached;

        D3D11_DEPTH_STENCIL_DESC desc = gameState != 0 ? DescOf(gameState) : DefaultDesc();
        desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK.D3D11_DEPTH_WRITE_MASK_ZERO;
        desc.DepthFunc      = D3D11_COMPARISON_FUNC.D3D11_COMPARISON_EQUAL;
        nint nearestOnlyState = CreateVariant(deviceContext, desc, gameState);
        Keep(gameState);
        _nearestOnlyStateByGameState[gameState] = nearestOnlyState;
        return nearestOnlyState;
    }

    private static D3D11_DEPTH_STENCIL_DESC DescOf(nint state)
    {
        D3D11_DEPTH_STENCIL_DESC desc = default;
        FfxD3D11Calls.D3D11_ID3D11DepthStencilState_GetDesc(state).fnptr!(state, &desc);
        return desc;
    }

    // Bot: What D3D uses while no depth-stencil state is set.
    private static D3D11_DEPTH_STENCIL_DESC DefaultDesc()
    {
        var face = new D3D11_DEPTH_STENCILOP_DESC
        {
            StencilFailOp      = D3D11_STENCIL_OP.D3D11_STENCIL_OP_KEEP,
            StencilDepthFailOp = D3D11_STENCIL_OP.D3D11_STENCIL_OP_KEEP,
            StencilPassOp      = D3D11_STENCIL_OP.D3D11_STENCIL_OP_KEEP,
            StencilFunc        = D3D11_COMPARISON_FUNC.D3D11_COMPARISON_ALWAYS,
        };
        return new D3D11_DEPTH_STENCIL_DESC
        {
            DepthEnable      = true,
            DepthWriteMask   = D3D11_DEPTH_WRITE_MASK.D3D11_DEPTH_WRITE_MASK_ALL,
            DepthFunc        = D3D11_COMPARISON_FUNC.D3D11_COMPARISON_LESS,
            StencilEnable    = false,
            StencilReadMask  = 0xFF,
            StencilWriteMask = 0xFF,
            FrontFace        = face,
            BackFace         = face,
        };
    }

    // Bot: Held so D3D can't recycle the address for a state of another desc while it keys the caches.
    private static void Keep(nint gameState)
    {
        if (gameState != 0) FfxD3D11Calls.ComAddRef(gameState).fnptr!(gameState);
    }

    private nint CreateVariant(ID3D11DeviceContext* deviceContext, D3D11_DEPTH_STENCIL_DESC desc, nint gameState)
    {
        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);

        nint variant = 0;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateDepthStencilState(device).fnptr!(device, &desc, &variant);
        FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);

        if (hr == HRESULT.S_OK && variant != 0) return variant;

        _logger.Warning($"[scene-mirror] could not make a depth state variant: 0x{(uint)hr:X8}");
        return gameState;
    }
}
