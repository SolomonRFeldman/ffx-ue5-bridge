using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads a draw's material constants out of the game's constant buffers - through the CPU-side
// shadow, never the GPU - and writes them into the per-draw slot arrays the pack shader uploads.
internal sealed unsafe class SceneMaterialSlotCapture
{
    private readonly PipelineStateShadow _pipeline;
    private readonly ConstantBufferShadow _shadow;
    private readonly SceneMaterialParameters _materialParameters;
    private readonly SceneMaterialColourCapture _materialColourCapture;
    private readonly SceneMaterialProbe _materialProbe;
    private readonly SceneTextureShare _textureShare;

    public SceneMaterialSlotCapture(
        PipelineStateShadow pipeline,
        ConstantBufferShadow shadow,
        SceneMaterialParameters materialParameters,
        SceneMaterialColourCapture materialColourCapture,
        SceneMaterialProbe materialProbe,
        SceneTextureShare textureShare)
    {
        _pipeline              = pipeline;
        _shadow                = shadow;
        _materialParameters    = materialParameters;
        _materialColourCapture = materialColourCapture;
        _materialProbe         = materialProbe;
        _textureShare          = textureShare;
    }

    public int CaptureMaterial(
        ID3D11Device* device, int slot, uint colourOffset, int alphaThresholdOffset, int animBlockOffset)
    {
        nint constantBuffer = _pipeline.PixelConstantBuffer;
        if (constantBuffer == 0 || !_materialColourCapture.EnsureCreated(device)) return -1;

        if (!TrackConstantBuffer(constantBuffer, out uint byteWidth)) return -1;
        if (colourOffset + SceneMaterialColourCapture.SpanBytes > byteWidth) return -1;

        byte* span = stackalloc byte[(int)SceneMaterialParameters.AnimBlockBytes];
        if (!_shadow.TryRead(constantBuffer, colourOffset, SceneMaterialColourCapture.SpanBytes, span))
            return -1;

        _materialColourCapture.WriteColour((uint)slot, span);

        // Bot: Whole 16-byte blocks, so align down and let the consumer pick the component.
        if (alphaThresholdOffset >= 0)
        {
            uint scalarBlock = (uint)alphaThresholdOffset & ~15u;
            if (scalarBlock + SceneMaterialColourCapture.SpanBytes <= byteWidth
             && _shadow.TryRead(constantBuffer, scalarBlock, SceneMaterialColourCapture.SpanBytes, span))
                _materialColourCapture.WriteScalarBlock((uint)slot, span);
        }

        if (animBlockOffset >= 0
         && (uint)animBlockOffset + SceneMaterialParameters.AnimBlockBytes <= byteWidth
         && _shadow.TryRead(constantBuffer, (uint)animBlockOffset,
                            SceneMaterialParameters.AnimBlockBytes, span))
            _materialColourCapture.WriteAnimBlock((uint)slot, span);

        return slot;
    }

    public int CaptureSoftParticleBlock(ID3D11Device* device, int slot, uint blockOffset)
    {
        nint constantBuffer = _pipeline.PixelConstantBuffer;
        if (constantBuffer == 0 || !_materialColourCapture.EnsureCreated(device)) return -1;

        if (!TrackConstantBuffer(constantBuffer, out uint byteWidth)) return -1;
        if (blockOffset + SceneMaterialColourCapture.SpanBytes > byteWidth) return -1;

        byte* span = stackalloc byte[(int)SceneMaterialParameters.AnimBlockBytes];
        if (!_shadow.TryRead(constantBuffer, blockOffset, SceneMaterialColourCapture.SpanBytes, span))
            return -1;

        _materialColourCapture.WriteScalarBlock((uint)slot, span);
        return slot;
    }

    // Bot: The material slot indexes this frame's span array, so a replayed record cannot keep the
    // one it was captured with. Geometry settles; cb0 still moves.
    public int Recapture(
        ID3D11DeviceContext* deviceContext, SceneDrawState state, SceneDrawRecord settled, int slot)
    {
        if (settled.MaterialSlot < 0) return -1;
        if (!_materialParameters.TryGetMaterialColourOffset(state.PixelShader, out uint colourOffset))
            return -1;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return -1;

        try
        {
            int alphaThresholdOffset =
                _materialParameters.TryGetAlphaThresholdOffset(state.PixelShader, out uint thresholdOffset)
                    ? (int)thresholdOffset
                    : -1;

            int animBlockOffset =
                _materialParameters.TryGetAnimBlockOffset(state.PixelShader, out uint blockOffset)
                    ? (int)blockOffset
                    : -1;

            return CaptureMaterial(device, slot, colourOffset, alphaThresholdOffset, animBlockOffset);
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    // Bot: AnimSampler..AnimSampler6 sit at t1-t6, so slot n holds layer n's texture.
    public int[]? ResolveAnimTextureIds(ID3D11DeviceContext* deviceContext, ID3D11Device* device)
    {
        int[] ids = new int[SceneGeometrySharedBuffer.AnimLayerCount];
        bool any = false;

        for (int layer = 0; layer < ids.Length; layer++)
        {
            ids[layer] = _materialProbe.ResolveTextureId(
                _pipeline.PixelShaderResource(layer + 1), device, deviceContext, _textureShare);
            any |= ids[layer] >= 0;
        }

        return any ? ids : null;
    }

    private bool TrackConstantBuffer(nint constantBuffer, out uint byteWidth)
    {
        var buffer = (ID3D11Buffer*)constantBuffer;

        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(buffer).fnptr!(buffer, &desc);

        byteWidth = desc.ByteWidth;
        _shadow.Track(constantBuffer, desc.ByteWidth);
        return byteWidth != 0;
    }
}
