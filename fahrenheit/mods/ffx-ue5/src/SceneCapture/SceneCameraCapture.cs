using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Grabs the first sufficiently large VS cb0 seen each frame - the scene camera block - and
// keeps it alive until the publish that carries it has run.
internal sealed unsafe class SceneCameraCapture
{
    private const uint CameraBlockBytes = 48 * 4;

    private nint _cb0;
    private bool _capturedThisFrame;

    public nint ConstantBuffer => _cb0;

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

            _capturedThisFrame = true;

            if (_cb0 != 0) FfxD3D11Calls.ComRelease(_cb0).fnptr!(_cb0);
            _cb0 = (nint)cb0;
            FfxD3D11Calls.ComAddRef(_cb0).fnptr!(_cb0);
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)cb0).fnptr!((nint)cb0);
        }
    }

    public void ReleaseAfterPublish()
    {
        if (_cb0 == 0) return;

        FfxD3D11Calls.ComRelease(_cb0).fnptr!(_cb0);
        _cb0 = 0;
    }
}
