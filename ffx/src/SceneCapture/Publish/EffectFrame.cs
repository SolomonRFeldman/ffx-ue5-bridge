using System;
using System.Collections.Generic;
using System.Numerics;

using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: Render thread. The effect draws captured in the frame being drawn. Their vertices stream out into one buffer and
// go to UE5 in a shared texture of the frame's own, which grows to the most vertices a frame has needed; every frame's
// draw list goes out, empty ones too, as UE5 takes the effects of the frame it shows by number.
internal sealed unsafe class EffectFrame : IMirrorFrameLayer
{
    public const uint MaxVertices = 1048576;

    private const uint TexelsPerVertex = 2;
    private const uint TextureWidth     = 16384;
    private const uint MinTextureHeight = 8;

    private readonly FhLogger _logger;
    private readonly SceneCaptureBuffers _buffers;
    private readonly EffectVertexPack _pack;
    private readonly EffectFrameChannel _channel = new();
    private readonly MirrorTexturePool _vertexTextures;
    private readonly DrawnCameraBlock _camera;

    private readonly List<SceneDrawRecord> _records = [];
    private readonly Dictionary<nint, int> _renderTargetCounts = new();

    private uint _appendOffset;
    private int  _entry = MirrorTexturePool.NoEntry;
    private nint _writeView;
    private uint _textureHeight = MinTextureHeight;
    private bool _denied;

    public EffectFrame(FhLogger logger, DrawnCameraBlock camera)
    {
        _logger  = logger;
        _camera  = camera;
        _buffers = new SceneCaptureBuffers(logger);
        _pack    = new EffectVertexPack(logger);
        _vertexTextures = new MirrorTexturePool(logger, "effect vertices", MirrorFrame.MaxFramesInFlight,
            new MirrorPoolTexture("FFX_GPU_EffectVertices_", DXGI_FORMAT.DXGI_FORMAT_R32G32B32A32_FLOAT,
                                  D3D11_BIND_FLAG.D3D11_BIND_UNORDERED_ACCESS));
        _channel.Open(logger);
        MirrorFrame.AddLayer(this);
    }

    public ID3D11Buffer* StreamOut => _buffers.StreamOut;

    // Bot: Room in the stream-output buffer for a draw's vertices, which Add then takes. False when the frame has none
    // left or isn't one UE5 gets.
    public bool TryReserve(ID3D11Device* device, ID3D11DeviceContext* deviceContext, uint vertexCount, out uint byteOffset)
    {
        byteOffset = _appendOffset;

        uint bytes = vertexCount * CanonicalVertex.StrideBytes;
        if (_records.Count == EffectFrameChannel.MaxDraws) return false;
        if (byteOffset + bytes > MaxVertices * CanonicalVertex.StrideBytes) return false;
        if (!EnsureEntry(device) || !EnsureRoom(device, (byteOffset + bytes) / CanonicalVertex.StrideBytes)) return false;

        // Bot: The capture shader drops whole triangles, so its reserved tail goes unwritten.
        _buffers.ZeroFillStreamRegion(deviceContext, byteOffset, bytes);
        return true;
    }

    public void Add(SceneDrawRecord record)
    {
        _records.Add(record);
        _appendOffset += record.VertexCount * CanonicalVertex.StrideBytes;
    }

    public void Finish(ID3D11DeviceContext* deviceContext, uint frameId)
    {
        if (_appendOffset > 0)
        {
            _pack.Pack(deviceContext, _appendOffset / CanonicalVertex.StrideBytes, _writeView, TextureWidth);
        }
        _channel.Publish(frameId, _entry, _textureHeight, DominantTargetRecords(), _camera);
        Reset();
    }

    public void Abandon() => Reset();

    private bool EnsureEntry(ID3D11Device* device)
    {
        if (_denied) return false;
        if (_entry != MirrorTexturePool.NoEntry) return true;

        if (!_buffers.EnsureStreamOutBuffer(device) || !_buffers.EnsureZeroBuffer(device)) return false;
        if (!_pack.EnsureCreated(device, _buffers.StreamOut)) return false;
        if (!MirrorFrame.EnsureFenceCreated(_logger, device) || !MirrorFrame.TryGetFrame(out uint frameId)) return false;

        _entry = _vertexTextures.Take(device, frameId, TextureWidth, _textureHeight);
        if (_entry != MirrorTexturePool.NoEntry && TryCreateWriteView(device)) return true;

        Deny();
        return false;
    }

    // Bot: The entry is this frame's alone until it's published, so it's made again larger before anything is packed.
    private bool EnsureRoom(ID3D11Device* device, uint vertexCount)
    {
        uint rows   = (vertexCount * TexelsPerVertex + TextureWidth - 1) / TextureWidth;
        uint height = Math.Max(MinTextureHeight, BitOperations.RoundUpToPowerOf2(rows));
        if (height <= _textureHeight) return true;

        _textureHeight = height;
        ReleaseWriteView();
        if (_vertexTextures.Resize(device, _entry, TextureWidth, _textureHeight) && TryCreateWriteView(device)) return true;

        Deny();
        return false;
    }

    private bool TryCreateWriteView(ID3D11Device* device)
    {
        _writeView = _pack.CreateWriteView(device, _vertexTextures.Texture(_entry, 0));
        return _writeView != 0;
    }

    private void ReleaseWriteView()
    {
        GpuTexture.Release(_writeView);
        _writeView = 0;
    }

    private void Deny()
    {
        _denied = true;
        MirrorFrame.MarkIncomplete();
    }

    private void Reset()
    {
        _records.Clear();
        _buffers.BeginFrame();
        _appendOffset = 0;
        _entry        = MirrorTexturePool.NoEntry;
        _denied       = false;
        ReleaseWriteView();
    }

    // Bot: Only the render target most draws went to is published; the rest are offscreen passes.
    private List<SceneDrawRecord> DominantTargetRecords()
    {
        _renderTargetCounts.Clear();
        foreach (SceneDrawRecord record in _records)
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

        if (dominantCount == _records.Count) return _records;

        var published = new List<SceneDrawRecord>(dominantCount);
        foreach (SceneDrawRecord record in _records)
        {
            if (record.RenderTarget == dominantTarget) published.Add(record);
        }
        return published;
    }
}
