using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Variant None means the draw is not an effect and stays on the ordinary scene path.
internal readonly struct SceneEffectDraw
{
    public required FfxEffectBlend   Blend           { get; init; }
    public required FfxEffectVariant Variant         { get; init; }
    public required int              ArtworkRegister { get; init; }

    // Bot: The vertex shader emitted NDC directly, so UE5 skips the unprojection.
    public required bool IsScreenSpace { get; init; }

    // Bot: Drawn with depth testing off (FFX's vfxnz* shaders), so it lands over everything already drawn.
    public required bool IgnoresDepth { get; init; }

    public bool IsEffect => Variant != FfxEffectVariant.None;

    public static SceneEffectDraw None => new()
    {
        Blend           = FfxEffectBlend.None,
        Variant         = FfxEffectVariant.None,
        ArtworkRegister = -1,
        IsScreenSpace   = false,
        IgnoresDepth    = false,
    };
}

// Bot: Decides whether a draw is a spell/vfx effect, and which shading model and blend equation it
// composites with. All four gates are load-bearing: the depth clears run real particle pixel
// shaders, and two pixel blobs are shared with non-vfx mains.
internal sealed unsafe class SceneEffectClassifier
{
    private readonly Dictionary<nint, (FfxEffectVariant Variant, int ArtworkRegister)> _pixelShaders = new();
    private readonly HashSet<nint> _worldSpaceVertexShaders = new();
    private readonly HashSet<nint> _screenSpaceVertexShaders = new();


    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        if (FfxEffectShaderTable.TryResolvePixel(
                FfxShaderHash.Of(e.Bytecode), out FfxEffectVariant variant, out int artworkRegister))
        {
            _pixelShaders[e.PixelShader] = (variant, artworkRegister);
        }
    }

    public void OnVertexShaderCreated(VertexShaderCreatedEventArgs e)
    {
        if (e.VertexShader == 0 || e.Bytecode.IsEmpty) return;

        ulong hash = FfxShaderHash.Of(e.Bytecode);

        if (FfxEffectShaderTable.IsWorldSpaceVertexShader(hash))
        {
            _worldSpaceVertexShaders.Add(e.VertexShader);
        }
        else if (FfxEffectShaderTable.IsScreenSpaceVertexShader(hash))
        {
            _screenSpaceVertexShaders.Add(e.VertexShader);
        }
    }

    public SceneEffectDraw Classify(in SceneDrawState state, nint depthStencilState, FfxMainShader main)
    {
        if (!_pixelShaders.TryGetValue(
                state.PixelShader, out (FfxEffectVariant Variant, int ArtworkRegister) pixel))
            return SceneEffectDraw.None;

        bool screenSpace = _screenSpaceVertexShaders.Contains(state.VertexShader);
        if (!screenSpace && !_worldSpaceVertexShaders.Contains(state.VertexShader))
            return SceneEffectDraw.None;

        // Bot: The transition's shards depth-sort against each other, so they write where no other
        // effect does; the gate still stands for the rest.
        EffectDepthUse depthUse = DepthUseOf(depthStencilState);
        bool writesDepthByDesign = main == FfxMainShader.Brokenscreen;
        if (!writesDepthByDesign && depthUse == EffectDepthUse.Writes) return SceneEffectDraw.None;

        if (!state.IsBlending) return SceneEffectDraw.None;

        FfxEffectBlend blend = FfxEffectBlendTable.Classify(
            state.Blend.SrcBlend, state.Blend.DestBlend, state.Blend.BlendOp);
        if (blend == FfxEffectBlend.None) return SceneEffectDraw.None;

        return new SceneEffectDraw
        {
            Blend           = blend,
            Variant         = pixel.Variant,
            ArtworkRegister = pixel.ArtworkRegister,
            IsScreenSpace   = screenSpace,
            IgnoresDepth    = depthUse == EffectDepthUse.Ignores,
        };
    }

    private enum EffectDepthUse { Writes, TestsOnly, Ignores }

    // Bot: FFX writes depth even for blended character surfaces, so the absent depth write is what
    // separates world-space effects from ordinary translucency. D3D11 writes no depth while the test
    // is off, whatever the write mask says.
    private static EffectDepthUse DepthUseOf(nint depthStencilState)
    {
        // Bot: Null is the D3D default state, which both tests and writes.
        if (depthStencilState == 0) return EffectDepthUse.Writes;

        D3D11_DEPTH_STENCIL_DESC desc = default;
        FfxD3D11Calls.D3D11_ID3D11DepthStencilState_GetDesc(depthStencilState)
            .fnptr!(depthStencilState, &desc);

        if (!desc.DepthEnable) return EffectDepthUse.Ignores;
        return desc.DepthWriteMask == D3D11_DEPTH_WRITE_MASK.D3D11_DEPTH_WRITE_MASK_ZERO
            ? EffectDepthUse.TestsOnly
            : EffectDepthUse.Writes;
    }
}
