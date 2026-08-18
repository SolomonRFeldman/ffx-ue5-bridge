using System.Collections.Generic;

using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

// Bot: Publishes a finished frame's records and captured vertex stream to the shared buffer:
// static region first, then materials, then the dynamic run with the frame camera.
internal sealed unsafe class SceneFramePublisher
{
    private readonly SceneGeometrySharedBuffer _sharedBuffer;
    private readonly SceneCaptureBuffers _buffers;
    private readonly SceneMaterialColourCapture _materialColourCapture;
    private readonly SceneCameraCapture _camera;
    private readonly StaticGeometryLedger _staticLedger;

    private readonly Dictionary<nint, int> _renderTargetCounts = new();

    public SceneFramePublisher(
        SceneGeometrySharedBuffer sharedBuffer,
        SceneCaptureBuffers buffers,
        SceneMaterialColourCapture materialColourCapture,
        SceneCameraCapture camera,
        StaticGeometryLedger staticLedger)
    {
        _sharedBuffer          = sharedBuffer;
        _buffers               = buffers;
        _materialColourCapture = materialColourCapture;
        _camera                = camera;
        _staticLedger          = staticLedger;
    }

    public void Publish(ID3D11DeviceContext* deviceContext, List<SceneDrawRecord> records, uint appendOffsetBytes)
    {
        if (_buffers.StreamOut == null || (appendOffsetBytes == 0 && records.Count == 0)) return;

        ID3D11Device* device = null;
        FfxD3D11Calls.D3D11_ID3D11DeviceContext_GetDevice(deviceContext).fnptr!(deviceContext, &device);
        if (device == null) return;

        try
        {
            if (!_sharedBuffer.EnsureCreated(device)) return;

            // Bot: Only the run captured this frame; static texels keep their positions afterwards.
            if (_staticLedger.PackVertexCount > 0)
            {
                _sharedBuffer.PublishStaticVertices(
                    deviceContext, _buffers.StreamOut,
                    _staticLedger.PackFirstVertex, _staticLedger.PackVertexCount, _materialColourCapture);
            }

            _materialColourCapture.Upload(deviceContext, (uint)records.Count);

            uint vertexCount = appendOffsetBytes / CanonicalVertex.StrideBytes;
            _sharedBuffer.Publish(deviceContext, _buffers.StreamOut, vertexCount, DominantTargetRecords(records),
                                  _camera.ConstantBuffer, _materialColourCapture);

            _camera.ReleaseAfterPublish();
        }
        finally
        {
            FfxD3D11Calls.ComRelease((nint)device).fnptr!((nint)device);
        }
    }

    // Bot: Only the render target most draws went to is published; the rest are offscreen passes.
    private List<SceneDrawRecord> DominantTargetRecords(List<SceneDrawRecord> records)
    {
        _renderTargetCounts.Clear();
        foreach (SceneDrawRecord record in records)
        {
            _renderTargetCounts[record.RenderTarget] = _renderTargetCounts.GetValueOrDefault(record.RenderTarget) + 1;
        }

        nint dominantTarget = 0;
        int dominantCount = 0;
        foreach ((nint target, int count) in _renderTargetCounts)
        {
            if (count > dominantCount)
            {
                dominantCount  = count;
                dominantTarget = target;
            }
        }

        if (dominantCount == records.Count) return records;

        var published = new List<SceneDrawRecord>(dominantCount);
        foreach (SceneDrawRecord record in records)
        {
            if (record.RenderTarget == dominantTarget) published.Add(record);
        }
        return published;
    }
}
