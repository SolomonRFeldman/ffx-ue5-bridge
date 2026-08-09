using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

internal enum SceneBlendMode
{
    Opaque      = 0,
    AlphaTested = 1,   // pixel shader discards; hard-edged cutout
    Translucent = 2,   // blend state enabled; sorted, soft-edged
}

// Classifies each draw from pixel-shader DISCARD (alpha test) and the bound blend state. Only
// destination-reading blends count as translucent - FFX leaves ordinary alpha blending enabled
// for most of the scene, and treating that as translucent turns solid walls see-through.
internal sealed unsafe class SceneBlendClassifier
{
    private readonly FhLogger _logger;

    private readonly Dictionary<nint, byte[]> _bytecodeByPixelShader = new();
    private readonly Dictionary<nint, bool> _discardsByPixelShader = new();
    private readonly Dictionary<nint, BlendKind> _blendKindByState = new();

    private int _unknownPixelShaderCount;
    private bool _unknownShaderWarningLogged;

    public SceneBlendClassifier(FhLogger logger) => _logger = logger;

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        _bytecodeByPixelShader[e.PixelShader] = e.Bytecode.ToArray();
    }

    public bool IsAlphaBlending(ID3D11DeviceContext* deviceContext) =>
        GetBlendKind(deviceContext) == BlendKind.AlphaBlend;

    public SceneBlendMode Classify(ID3D11DeviceContext* deviceContext)
    {
        if (deviceContext == null) return SceneBlendMode.Opaque;

        BlendKind blend = GetBlendKind(deviceContext);

        if (blend == BlendKind.Additive) return SceneBlendMode.Translucent;

        if (DoesPixelShaderDiscard(deviceContext)) return SceneBlendMode.AlphaTested;

        if (blend == BlendKind.AlphaBlend) return SceneBlendMode.AlphaTested;

        return SceneBlendMode.Opaque;
    }

    private enum BlendKind
    {
        None,
        AlphaBlend,   // SrcAlpha / InvSrcAlpha - usually a no-op over opaque textures
        Additive,     // reads the destination for real
    }

    public void EndFrame(int keptDrawCount)
    {
        if (_unknownShaderWarningLogged || keptDrawCount < 40) return;
        _unknownShaderWarningLogged = true;

        if (_unknownPixelShaderCount > 0)
        {
            _logger.Warning(
                $"[blend-probe] {_unknownPixelShaderCount} pixel shader(s) had no recorded bytecode and were " +
                "assumed opaque - they were created before this module subscribed, so any alpha test in them is lost");
        }
    }

    // Whether the bound permutation compiles a discard - compile-time, so unlike blend state it
    // does not flap between frames.
    public bool DoesPixelShaderDiscard(ID3D11DeviceContext* deviceContext)
    {
        nint pixelShader = 0;
        uint classInstanceCount = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_PSGetShader(deviceContext)
            .fnptr!(deviceContext, &pixelShader, 0, &classInstanceCount);
        if (pixelShader == 0) return false;

        try
        {
            if (_discardsByPixelShader.TryGetValue(pixelShader, out bool cached)) return cached;

            if (!_bytecodeByPixelShader.TryGetValue(pixelShader, out byte[]? bytecode))
            {
                _unknownPixelShaderCount++;
                _discardsByPixelShader[pixelShader] = false;
                return false;
            }

            bool discards = DxbcShaderAnalysis.ContainsDiscard(bytecode);
            _discardsByPixelShader[pixelShader] = discards;
            return discards;
        }
        finally
        {
            FfxD3D11Calls.ComRelease(pixelShader).fnptr!(pixelShader);
        }
    }

    private BlendKind GetBlendKind(ID3D11DeviceContext* deviceContext)
    {
        nint blendState = 0;
        float* blendFactor = stackalloc float[4];
        uint sampleMask = 0;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetBlendState(deviceContext)
            .fnptr!(deviceContext, &blendState, blendFactor, &sampleMask);

        if (blendState == 0) return BlendKind.None;

        try
        {
            if (_blendKindByState.TryGetValue(blendState, out BlendKind cached)) return cached;

            D3D11_BLEND_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11BlendState_GetDesc(blendState).fnptr!(blendState, &desc);

            BlendKind kind = ClassifyBlendDesc(desc);
            _blendKindByState[blendState] = kind;
            return kind;
        }
        finally
        {
            FfxD3D11Calls.ComRelease(blendState).fnptr!(blendState);
        }
    }

    private static BlendKind ClassifyBlendDesc(D3D11_BLEND_DESC desc)
    {
        if (desc.RenderTarget._0.BlendEnable == 0) return BlendKind.None;

        D3D11_BLEND source      = desc.RenderTarget._0.SrcBlend;
        D3D11_BLEND destination = desc.RenderTarget._0.DestBlend;

        if (source == D3D11_BLEND.D3D11_BLEND_ONE && destination == D3D11_BLEND.D3D11_BLEND_ZERO)
            return BlendKind.None;

        if (destination == D3D11_BLEND.D3D11_BLEND_INV_SRC_ALPHA)
            return BlendKind.AlphaBlend;

        return BlendKind.Additive;
    }
}
