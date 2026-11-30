using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

namespace FfxUe5;

// Clones each texture bound during scene draws into a shared texture "FFX_GPU_Texture_<session>_<id>",
// refreshed while still drawn and evicted once stale. Ids are never reused.
internal sealed unsafe class SceneTextureShare
{
    private const int MaxSharedTextures = 2048;

    private const uint EvictAfterUnseenFrames = 1800;
    private const uint EvictionSweepIntervalFrames = 300;

    private const uint CapWarningIntervalFrames = 300;

    private const uint RefreshIntervalFrames = 60;

    private const string SharedNamePrefix = "FFX_GPU_Texture_";

    private sealed class SharedTextureEntry
    {
        public required nint Clone;
        public required nint SharedHandle;
        public uint LastSeenFrame;
        public uint LastCopyFrame;

        // Bot: Render-target sources are redrawn per frame; the ordinary refresh interval is too slow.
        public required bool Dynamic;
    }

    private readonly FhLogger _logger;
    private readonly NativeDrawGate _nativeDraws;
    private readonly Dictionary<int, SharedTextureEntry> _entries = new();

    private readonly HashSet<int> _failedTextureIds = new();

    private uint _frameIndex;

    private uint _capWarningFrame;
    private int  _capWarnings;
    private int  _unsharedSinceWarning;

    public SceneTextureShare(FhLogger logger, NativeDrawGate nativeDraws)
    {
        _logger = logger;
        _nativeDraws = nativeDraws;
    }

    public void BeginFrame()
    {
        _frameIndex++;
        if (_frameIndex % EvictionSweepIntervalFrames == 0) EvictStale();
    }

    public void EnsureShared(ID3D11Device* device, ID3D11DeviceContext* deviceContext, nint sourceTexture, int textureId)
    {
        if (device == null || deviceContext == null || sourceTexture == 0) return;

        _nativeDraws.NoteSharedTexture(sourceTexture);

        if (_entries.TryGetValue(textureId, out SharedTextureEntry? entry))
        {
            entry.LastSeenFrame = _frameIndex;

            bool copiedThisFrame = entry.LastCopyFrame == _frameIndex;

            if ((entry.Dynamic && !copiedThisFrame)
             || _frameIndex - entry.LastCopyFrame >= RefreshIntervalFrames)
            {
                FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext)
                    .fnptr!(deviceContext, (ID3D11Resource*)entry.Clone, 0, 0, 0, 0, (ID3D11Resource*)sourceTexture, 0, null);
                entry.LastCopyFrame = _frameIndex;
            }
            return;
        }

        if (_failedTextureIds.Contains(textureId)) return;

        if (_entries.Count >= MaxSharedTextures && !EvictLeastRecentlySeen())
        {
            WarnCapReached(textureId);
            return;
        }

        D3D11_TEXTURE2D_DESC sourceDesc;
        FfxD3D11Calls.D3D11_ID3D11Texture2D_GetDesc(sourceTexture).fnptr!(sourceTexture, &sourceDesc);

        if (sourceDesc.Width == 0 || sourceDesc.Height == 0 || sourceDesc.ArraySize != 1 || sourceDesc.SampleDesc.Count != 1)
        {
            // Bot: Named rather than silently dropped: an unshared effect texture renders white, which
            // reads as a shading bug rather than a missing texture.
            _logger.Warning(
                $"[scene-share] texture {textureId} not shareable: {sourceDesc.Width}x{sourceDesc.Height} " +
                $"format={sourceDesc.Format} array={sourceDesc.ArraySize} samples={sourceDesc.SampleDesc.Count}");

            _failedTextureIds.Add(textureId);
            return;
        }

        var cloneDesc = new D3D11_TEXTURE2D_DESC
        {
            Width          = sourceDesc.Width,
            Height         = sourceDesc.Height,
            MipLevels      = 1,   // sharing requires a non-mipmapped texture
            ArraySize      = 1,
            Format         = sourceDesc.Format,
            SampleDesc     = sourceDesc.SampleDesc,
            Usage          = D3D11_USAGE.D3D11_USAGE_DEFAULT,
            BindFlags      = D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE,
            CPUAccessFlags = 0,
            MiscFlags      = D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED
                           | D3D11_RESOURCE_MISC_FLAG.D3D11_RESOURCE_MISC_SHARED_NTHANDLE,
        };

        ID3D11Texture2D* clone = null;
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateTexture2D(device).fnptr!(device, &cloneDesc, null, &clone);
        if (hr != HRESULT.S_OK || clone == null)
        {
            _logger.Warning(
                $"[texture-share] Clone of texture {textureId} failed: 0x{(uint)hr:X8} " +
                $"({sourceDesc.Width}x{sourceDesc.Height} {sourceDesc.Format})");
            _failedTextureIds.Add(textureId);
            return;
        }

        FfxD3D11Calls.D3D11_ID3D11DeviceContext_CopySubresourceRegion(deviceContext)
            .fnptr!(deviceContext, (ID3D11Resource*)clone, 0, 0, 0, 0, (ID3D11Resource*)sourceTexture, 0, null);

        string sharedName = $"{SharedNamePrefix}{FfxSession.Id}_{textureId}";
        nint sharedHandle = ExportSharedHandle((ID3D11Resource*)clone, sharedName);
        if (sharedHandle == 0)
        {
            FfxD3D11Calls.ComRelease((nint)clone).fnptr!((nint)clone);
            _failedTextureIds.Add(textureId);
            return;
        }

        _entries[textureId] = new SharedTextureEntry
        {
            Clone         = (nint)clone,
            SharedHandle  = sharedHandle,
            LastSeenFrame = _frameIndex,
            LastCopyFrame = _frameIndex,
            Dynamic       = (sourceDesc.BindFlags & D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET) != 0,
        };
    }

    private void WarnCapReached(int textureId)
    {
        _unsharedSinceWarning++;

        if (_capWarnings > 0 && _frameIndex - _capWarningFrame < CapWarningIntervalFrames) return;

        _logger.Warning(
            $"[texture-share] {MaxSharedTextures}-texture cap reached with every entry drawn this frame, so " +
            $"nothing is evictable; {_unsharedSinceWarning} draw(s) since the last report go unshared and " +
            $"render white, most recently texture {textureId}");

        _capWarningFrame = _frameIndex;
        _capWarnings++;
        _unsharedSinceWarning = 0;
    }

    private void EvictStale()
    {
        List<int>? staleIds = null;
        foreach ((int id, SharedTextureEntry entry) in _entries)
        {
            if (_frameIndex - entry.LastSeenFrame > EvictAfterUnseenFrames)
                (staleIds ??= new List<int>()).Add(id);
        }
        if (staleIds == null) return;

        foreach (int id in staleIds) Evict(id);
    }

    private bool EvictLeastRecentlySeen()
    {
        int lruId = -1;
        uint lruFrame = uint.MaxValue;
        foreach ((int id, SharedTextureEntry entry) in _entries)
        {
            if (entry.LastSeenFrame >= _frameIndex) continue;  // drawn this frame - still in use
            if (entry.LastSeenFrame < lruFrame)
            {
                lruFrame = entry.LastSeenFrame;
                lruId    = id;
            }
        }
        if (lruId < 0) return false;

        Evict(lruId);
        return true;
    }

    private void Evict(int textureId)
    {
        if (!_entries.Remove(textureId, out SharedTextureEntry? entry)) return;

        SharedResourceHandle.Close(entry.SharedHandle);
        FfxD3D11Calls.ComRelease(entry.Clone).fnptr!(entry.Clone);
    }

    private nint ExportSharedHandle(ID3D11Resource* resource, string sharedName)
    {
        if (SharedResourceHandle.TryExport(resource, sharedName, out nint sharedHandle, out HRESULT hr))
            return sharedHandle;

        _logger.Warning($"[texture-share] Sharing '{sharedName}' failed: 0x{(uint)hr:X8}");
        return 0;
    }
}
