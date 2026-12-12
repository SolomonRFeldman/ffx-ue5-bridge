using System;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Takes the frame's camera from its first VS cb0 that actually carries a perspective scene camera.
internal sealed unsafe class SceneCameraCapture
{
    private const uint CameraBlockBytes = 48 * 4;

    private const uint ProjectionZToClipW = 46 * sizeof(float);

    private readonly ConstantBufferShadow _shadow;

    private readonly DrawnCameraBlock _drawnCamera;

    private bool _capturedThisFrame;

    public SceneCameraCapture(ConstantBufferShadow shadow, DrawnCameraBlock drawnCamera)
    {
        _shadow      = shadow;
        _drawnCamera = drawnCamera;
    }

    public bool HasCameraThisFrame => _capturedThisFrame;

    public void BeginFrame() => _capturedThisFrame = false;

    public void CaptureFrom(ID3D11DeviceContext* deviceContext)
    {
        if (_capturedThisFrame) return;

        ID3D11Buffer* cb0 = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_VSGetConstantBuffers(deviceContext).fnptr!(deviceContext, 0, 1, &cb0);
        if (cb0 == null) return;

        try
        {
            D3D11_BUFFER_DESC desc;
            FfxD3D11Calls.D3D11_ID3D11Buffer_GetDesc(cb0).fnptr!(cb0, &desc);
            if (desc.ByteWidth < CameraBlockBytes) return;

            if (IsOrthographic((nint)cb0, desc.ByteWidth)) return;

            // Bot: A buffer seen for the first time has no shadow yet; a later draw's write to it fills one.
            _drawnCamera.CaptureFromShadow((nint)cb0, desc.ByteWidth);
            _capturedThisFrame = _drawnCamera.HasBlock;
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
}
