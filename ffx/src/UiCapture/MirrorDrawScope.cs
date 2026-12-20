using System;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Borrows the pipeline for a mirrored draw: captures what the replay overwrites, points the output
// merger at the mirror, and puts the game's state back on Dispose. Without this the game's own draw
// of the next element inherits the mirror's target, and every reference taken leaks per draw.
internal unsafe ref struct MirrorDrawScope
{
    private readonly ID3D11DeviceContext* _deviceContext;

    private ID3D11RenderTargetView* _renderTargetView;
    private ID3D11DepthStencilView* _depthStencilView;
    private nint _blendState;
    private nint _geometryShader;
    private uint _sampleMask;
    private float _blendFactorR;
    private float _blendFactorG;
    private float _blendFactorB;
    private float _blendFactorA;

    [ThreadStatic] private static int _borrowedDepth;

    public static bool IsBorrowed => _borrowedDepth > 0;

    private MirrorDrawScope(ID3D11DeviceContext* deviceContext)
    {
        _deviceContext = deviceContext;
        _borrowedDepth++;

        ID3D11RenderTargetView* renderTargetView = null;
        ID3D11DepthStencilView* depthStencilView = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetRenderTargets(deviceContext)
            .fnptr!(deviceContext, 1, &renderTargetView, &depthStencilView);

        nint blendState = 0;
        uint sampleMask = 0;
        float* blendFactor = stackalloc float[4];
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMGetBlendState(deviceContext)
            .fnptr!(deviceContext, &blendState, blendFactor, &sampleMask);

        // Bot: The scene capture leaves its stream-out geometry shader bound after a captured draw, so a
        // mirrored draw would otherwise run through it and append UI into the geometry stream.
        nint geometryShader = 0;
        uint classInstances = 0;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSGetShader(deviceContext)
            .fnptr!(deviceContext, &geometryShader, 0, &classInstances);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_SOSetTargets(deviceContext).fnptr!(deviceContext, 0, null, null);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(deviceContext).fnptr!(deviceContext, 0, 0, 0);

        _renderTargetView = renderTargetView;
        _depthStencilView = depthStencilView;
        _blendState       = blendState;
        _geometryShader   = geometryShader;
        _sampleMask       = sampleMask;
        _blendFactorR     = blendFactor[0];
        _blendFactorG     = blendFactor[1];
        _blendFactorB     = blendFactor[2];
        _blendFactorA     = blendFactor[3];
    }

    public static MirrorDrawScope Capture(ID3D11DeviceContext* deviceContext) => new(deviceContext);

    public ID3D11BlendState* GameBlendState => (ID3D11BlendState*)_blendState;

    public void BindMirror(ID3D11RenderTargetView* renderTargetView,
                           ID3D11DepthStencilView* depthStencilView,
                           ID3D11BlendState* blendState)
    {
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(_deviceContext)
            .fnptr!(_deviceContext, 1, &renderTargetView, depthStencilView);

        if (blendState != null) SetBlendState((nint)blendState);
    }

    public void Dispose()
    {
        ID3D11RenderTargetView* renderTargetView = _renderTargetView;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GSSetShader(_deviceContext)
            .fnptr!(_deviceContext, _geometryShader, 0, 0);
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetRenderTargets(_deviceContext)
            .fnptr!(_deviceContext, 1, &renderTargetView, _depthStencilView);
        SetBlendState(_blendState);

        ReleaseIfSet(_geometryShader);
        ReleaseIfSet((nint)_renderTargetView);
        ReleaseIfSet((nint)_depthStencilView);
        ReleaseIfSet(_blendState);

        _borrowedDepth--;
    }

    private void SetBlendState(nint blendState)
    {
        float* blendFactor = stackalloc float[4];
        blendFactor[0] = _blendFactorR;
        blendFactor[1] = _blendFactorG;
        blendFactor[2] = _blendFactorB;
        blendFactor[3] = _blendFactorA;

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_OMSetBlendState(_deviceContext)
            .fnptr!(_deviceContext, blendState, blendFactor, _sampleMask);
    }

    private static void ReleaseIfSet(nint comObject)
    {
        if (comObject != 0) FfxD3D11Calls.ComRelease(comObject).fnptr!(comObject);
    }
}
