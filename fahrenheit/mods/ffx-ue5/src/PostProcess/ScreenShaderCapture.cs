using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit.Events;

namespace FfxUe5;

// Bot: The screen shaders FFX ran on a frame and the parameters they ran with, read out of their own
// constant buffers through the CPU-side shadow at the offsets each blob's reflection declares.
internal readonly record struct ScreenShaderFrame(
    byte Draws, float CoverR, float CoverG, float CoverB, float CoverA);

internal sealed unsafe class ScreenShaderCapture
{
    private const string GlobalsBufferName = "$Globals";
    private const string OutputScaleName   = "OutputScale";

    private const int NotPresent = -1;

    private readonly PipelineStateShadow _pipeline;
    private readonly ConstantBufferShadow _shadow;

    private readonly Dictionary<nint, int> _outputScaleOffsets = new();

    private byte  _draws;
    private float _coverR;
    private float _coverG;
    private float _coverB;
    private float _coverA;

    public ScreenShaderCapture(PipelineStateShadow pipeline, ConstantBufferShadow shadow)
    {
        _pipeline = pipeline;
        _shadow   = shadow;
    }

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        _outputScaleOffsets[e.PixelShader] =
            DxbcConstantBuffer.TryFindVariableOffset(
                e.Bytecode, GlobalsBufferName, OutputScaleName, out uint offset)
                ? (int)offset
                : NotPresent;
    }

    public ScreenShaderFrame Take()
    {
        var frame = new ScreenShaderFrame(_draws, _coverR, _coverG, _coverB, _coverA);

        _draws  = 0;
        _coverR = _coverG = _coverB = _coverA = 0.0f;
        return frame;
    }

    public void NoteDraw(FfxMainShader main, nint pixelShader)
    {
        _draws |= main switch
        {
            FfxMainShader.Blendframe   => ScreenFilterDraw.BlendFrame,
            FfxMainShader.Brokenscreen => ScreenFilterDraw.BrokenScreen,
            _                          => (byte)0,
        };

        NoteCover(main, pixelShader);
    }

    // Bot: An empty t0 is what separates the quad kit's flat fill from its textured blits, so the
    // cover is recognised by the absent texture rather than by blob identity.
    private void NoteCover(FfxMainShader main, nint pixelShader)
    {
        if (main != FfxMainShader.Brokenscreen || _pipeline.PixelShaderResource(0) != 0) return;

        if (!_outputScaleOffsets.TryGetValue(pixelShader, out int offset) || offset == NotPresent) return;

        float* colour = stackalloc float[4];
        if (!TryRead((uint)offset, colour)) return;

        _coverR = colour[0];
        _coverG = colour[1];
        _coverB = colour[2];
        _coverA = colour[3];
        _draws |= ScreenFilterDraw.ScreenCover;
    }

    private bool TryRead(uint offset, float* destination)
    {
        const uint Float4Bytes = 16;

        nint constantBuffer = _pipeline.PixelConstantBuffer;
        if (constantBuffer == 0) return false;

        var buffer = (ID3D11Buffer*)constantBuffer;
        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(buffer).fnptr!(buffer, &desc);

        if (offset + Float4Bytes > desc.ByteWidth) return false;

        _shadow.Track(constantBuffer, desc.ByteWidth);
        return _shadow.TryRead(constantBuffer, offset, Float4Bytes, (byte*)destination);
    }
}
