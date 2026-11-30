using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: One shared texture of an entry: its name base and format. An entry's texture T is named
// {NameBase}{session}_{entry} for UE5 to open.
internal readonly record struct MirrorPoolTexture(string NameBase, DXGI_FORMAT Format);

// Bot: Render thread. Shared render targets a frame's mirror layer draws into, taken per frame. An entry is reused once
// UE5 can no longer read the frame it last held, and a new one is made while none is free, so the pool holds as many
// frames as are really in flight.
internal sealed unsafe class MirrorTexturePool
{
    public const int NoEntry = -1;

    private sealed class Entry
    {
        public readonly nint[] Textures;
        public readonly nint[] SharedHandles;
        public readonly nint[] Views;
        public uint FrameId;

        public Entry(int textureCount)
        {
            Textures      = new nint[textureCount];
            SharedHandles = new nint[textureCount];
            Views         = new nint[textureCount];
        }
    }

    private readonly FhLogger _logger;
    private readonly string _name;
    private readonly MirrorPoolTexture[] _textures;
    private readonly int _capacity;
    private readonly List<Entry> _entries = [];
    private readonly Ue5MirrorReads _ue5Reads = new();

    private uint _width;
    private uint _height;
    private int  _exhaustedFrames;

    public MirrorTexturePool(FhLogger logger, string name, int capacity, params MirrorPoolTexture[] textures)
    {
        _logger   = logger;
        _name     = name;
        _capacity = capacity;
        _textures = textures;
    }

    public ID3D11Resource* Texture(int entry, int texture) => (ID3D11Resource*)_entries[entry].Textures[texture];

    public ID3D11RenderTargetView* View(int entry, int texture) => (ID3D11RenderTargetView*)_entries[entry].Views[texture];

    // Bot: The entry frame frameId draws into, or NoEntry when every entry is still read by UE5 and the pool is full.
    // Every entry has the size of the first one taken.
    public int Take(ID3D11Device* device, uint frameId, uint width, uint height)
    {
        if (_entries.Count == 0)
        {
            _width  = width;
            _height = height;
        }

        _ue5Reads.Refresh();
        int entry = FindFree(frameId);
        if (entry == NoEntry) entry = TryAdd(device);
        if (entry == NoEntry) return NoEntry;

        _entries[entry].FrameId = frameId;
        return entry;
    }

    public void Clear(ID3D11DeviceContext* deviceContext, int entry, int texture, float* value)
        => FfxD3D11Calls.D3D11_ID3D11DeviceContext_ClearRenderTargetView(deviceContext)
            .fnptr!(deviceContext, View(entry, texture), value);

    private int FindFree(uint frameId)
    {
        for (int index = 0; index < _entries.Count; index++)
        {
            Entry entry = _entries[index];
            if (entry.FrameId == frameId || _ue5Reads.StillReads(entry.FrameId)) continue;
            return index;
        }
        return NoEntry;
    }

    private int TryAdd(ID3D11Device* device)
    {
        if (_entries.Count == _capacity)
        {
            if (++_exhaustedFrames % 30 == 1)
            {
                _logger.Warning($"[mirror-pool] {_name}: all {_capacity} entries are still read by UE5 ({_ue5Reads.Describe()}); the frame isn't published ({_exhaustedFrames} so far)");
            }
            return NoEntry;
        }

        int index = _entries.Count;
        var entry = new Entry(_textures.Length);
        for (int texture = 0; texture < _textures.Length; texture++)
        {
            if (!TryCreate(device, entry, index, texture))
            {
                Release(entry);
                return NoEntry;
            }
        }

        _entries.Add(entry);
        _logger.Info($"[mirror-pool] {_name}: entry {index} created at {_width}x{_height}");
        return index;
    }

    private bool TryCreate(ID3D11Device* device, Entry entry, int index, int texture)
    {
        MirrorPoolTexture kind = _textures[texture];
        string sharedName = $"{kind.NameBase}{MirrorSession.Id}_{index}";

        ID3D11Texture2D* created = MirrorTexture.Create(
            _logger, device, sharedName, _width, _height, kind.Format,
            D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE, shared: true);
        if (created == null) return false;
        entry.Textures[texture] = (nint)created;

        if (!SharedResourceHandle.TryExport((ID3D11Resource*)created, sharedName, out entry.SharedHandles[texture], out HRESULT hr))
        {
            _logger.Warning($"[mirror-pool] sharing '{sharedName}' failed: 0x{(uint)hr:X8}");
            return false;
        }

        ID3D11RenderTargetView* view = null;
        hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateRenderTargetView(device)
            .fnptr!(device, (ID3D11Resource*)created, null, &view);
        if (hr != HRESULT.S_OK || view == null)
        {
            _logger.Warning($"[mirror-pool] '{sharedName}' CreateRenderTargetView failed: 0x{(uint)hr:X8}");
            return false;
        }

        entry.Views[texture] = (nint)view;
        return true;
    }

    private static void Release(Entry entry)
    {
        for (int texture = 0; texture < entry.Textures.Length; texture++)
        {
            MirrorTexture.Release(entry.Views[texture]);
            SharedResourceHandle.Close(entry.SharedHandles[texture]);
            MirrorTexture.Release(entry.Textures[texture]);
        }
    }
}
