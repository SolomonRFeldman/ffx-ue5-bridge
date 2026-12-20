using System;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Reads scene.ViewProjection2's depth mapping, ndc = b - a/distance, off a backdrop draw's
// constant buffer, expressed against the value the capture stores. Row 3 must be (0, 0, -1, 0) -
// a bare axis-aligned frustum - or nothing is published.
internal sealed unsafe class BackdropDepthCapture
{
    private const uint MatrixBytes  = 64;
    private const int  MatrixFloats = 16;

    // Bot: scene.ViewProjection2's offset inside the `scene` block $Globals reflection locates.
    private const uint SceneViewProjection2Offset = 208;

    private readonly ConstantBufferShadow _shadow;

    public BackdropDepthCapture(ConstantBufferShadow shadow) => _shadow = shadow;

    public BackdropDepth Current { get; private set; }

    public bool CapturedThisFrame { get; private set; }

    public void BeginFrame() => CapturedThisFrame = false;

    public void CaptureFrom(nint constantBuffer, byte[]? vertexShaderBytecode)
    {
        if (CapturedThisFrame || constantBuffer == 0) return;
        if (vertexShaderBytecode == null || vertexShaderBytecode.Length == 0) return;

        if (!DxbcConstantBuffer.TryFindVariableOffset(
                vertexShaderBytecode, "$Globals", "scene", out uint scene))
            return;

        D3D11_BUFFER_DESC desc;
        FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc((ID3D11Buffer*)constantBuffer)
            .fnptr!((ID3D11Buffer*)constantBuffer, &desc);
        _shadow.Track(constantBuffer, desc.ByteWidth);

        uint offset = scene + SceneViewProjection2Offset;
        if (offset + MatrixBytes > desc.ByteWidth) return;

        float* m = stackalloc float[MatrixFloats];
        if (!_shadow.TryRead(constantBuffer, offset, MatrixBytes, (byte*)m)) return;

        if (Math.Abs(m[12]) > 1e-6f || Math.Abs(m[13]) > 1e-6f
         || Math.Abs(m[14] + 1.0f) > 1e-6f || Math.Abs(m[15]) > 1e-6f)
            return;

        // Bot: clip.z = m22*z + m32 over clip.w = -z gives ndc = -m22 + m32/distance, so b = -m22
        // and a = -m32. The vertex program then stores (ndc + 1) * 0.5, and a/(b - (2z-1)) is
        // (a/2)/(((b+1)/2) - z), which is what goes out.
        double b = -m[10];
        double a = -m[11];

        Current = new BackdropDepth((float)(a * 0.5), (float)((b + 1.0) * 0.5), HasValues: true);
        CapturedThisFrame = true;
    }
}
