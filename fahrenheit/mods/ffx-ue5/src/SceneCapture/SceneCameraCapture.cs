using System;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Grabs the first VS cb0 each frame that actually carries a perspective scene camera, and keeps
// it alive until the publish that carries it has run.
internal sealed unsafe class SceneCameraCapture
{
    private const uint CameraBlockBytes = 48 * 4;

    private const uint ProjectionZToClipW = 46 * sizeof(float);

    private readonly ConstantBufferShadow _shadow;

    private nint _cb0;
    private uint _cb0ByteWidth;
    private bool _capturedThisFrame;

    public SceneCameraCapture(ConstantBufferShadow shadow) => _shadow = shadow;

    public nint ConstantBuffer => _cb0;

    public uint ConstantBufferByteWidth => _cb0ByteWidth;

    public bool HasCameraThisFrame => _capturedThisFrame;

    public void BeginFrame() => _capturedThisFrame = false;

    public bool CaptureFrom(ID3D11DeviceContext* deviceContext)
    {
        if (_capturedThisFrame) return false;

        ID3D11Buffer* cb0 = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_VSGetConstantBuffers(deviceContext).fnptr!(deviceContext, 0, 1, &cb0);
        if (cb0 == null) return false;

        try
        {
            D3D11_BUFFER_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(cb0).fnptr!(cb0, &desc);
            if (desc.ByteWidth < CameraBlockBytes) return false;

            if (IsOrthographic((nint)cb0, desc.ByteWidth)) return false;

            _capturedThisFrame = true;

            if (_cb0 != 0) FfxD3D11Calls.ComRelease(_cb0).fnptr!(_cb0);
            _cb0 = (nint)cb0;
            _cb0ByteWidth = desc.ByteWidth;
            FfxD3D11Calls.ComAddRef(_cb0).fnptr!(_cb0);
            return true;
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)cb0).fnptr!((nint)cb0);
        }
    }

    private bool IsOrthographic(nint constantBuffer, uint byteWidth)
    {
        _shadow.Track(constantBuffer, byteWidth);

        float zToClipW;
        if (!_shadow.TryRead(constantBuffer, ProjectionZToClipW, sizeof(float), (byte*)&zToClipW))
            return false;

        return MathF.Abs(zToClipW) < 0.5f;
    }

    public void ReleaseAfterPublish()
    {
        if (_cb0 == 0) return;

        FfxD3D11Calls.ComRelease(_cb0).fnptr!(_cb0);
        _cb0 = 0;
    }
}
