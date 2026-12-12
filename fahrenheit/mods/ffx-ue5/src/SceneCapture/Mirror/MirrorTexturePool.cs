using System.Collections.Generic;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;
using Windows.Win32.Graphics.Dxgi.Common;

using Fahrenheit;

namespace FfxUe5;

// Bot: One shared texture of an entry: its name base, format and what it is bound as besides a target and a resource.
// An entry's texture T is named {NameBase}{session}_{entry} for UE5 to open.
internal readonly record struct MirrorPoolTexture(string NameBase, DXGI_FORMAT Format, D3D11_BIND_FLAG ExtraBinds = default);

// Bot: Render thread. Shared render targets a frame's mirror layer draws into, taken per frame. An entry is reused once
// UE5 can no longer read the frame it last held, and a new one is made while none is free, so the pool holds as many
// frames as are really in flight. An entry reused at another size is made again under its own name; UE5 reopens its
// entries once the frame's screen generation changes.
internal sealed unsafe class MirrorTexturePool
{
    public const int NoEntry = -1;

    private sealed class Entry
    {
        public readonly nint[] Textures;
        public readonly nint[] SharedHandles;
        public readonly nint[] Views;
        public uint FrameId;
        public uint Width;
        public uint Height;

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

    private int _exhaustedFrames;

    public MirrorTexturePool(FhLogger logger, string name, int capacity, params MirrorPoolTexture[] textures)
    {
        _logger   = logger;
        _name     = name;
        _capacity = capacity;
        _textures = textures;
    }

    public ID3D11Resource* Texture(int entry, int texture) => (ID3D11Resource*)_entries[entry].Textures[texture];

    public ID3D11RenderTargetView* View(int entry, int texture) => (ID3D11RenderTargetView*)_entries[entry].Views[texture];

    // Bot: The entry frame frameId draws into, at width x height, or NoEntry when every entry is still read by UE5 and
    // the pool is full.
    public int Take(ID3D11Device* device, uint frameId, uint width, uint height)
    {
        _ue5Reads.Refresh();
        int entry = FindFree(frameId);
        if (entry == NoEntry) entry = TryAdd(device, width, height);
        else if (!IsSized(_entries[entry], width, height) && !TryRemake(device, entry, width, height)) entry = NoEntry;
        if (entry == NoEntry) return NoEntry;

        _entries[entry].FrameId = frameId;
        return entry;
    }

    // Bot: Makes the entry this frame took again at another size; false leaves it without textures.
    public bool Resize(ID3D11Device* device, int entry, uint width, uint height)
    {
        uint frameId = _entries[entry].FrameId;
        bool remade  = TryRemake(device, entry, width, height);
        _entries[entry].FrameId = frameId;
        return remade;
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

    private static bool IsSized(Entry entry, uint width, uint height) => entry.Width == width && entry.Height == height;

    private int TryAdd(ID3D11Device* device, uint width, uint height)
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
        Entry? entry = TryCreate(device, index, width, height);
        if (entry == null) return NoEntry;

        _entries.Add(entry);
        return index;
    }

    // Bot: The old textures go first, freeing their names; UE5 keeps any it still holds open.
    private bool TryRemake(ID3D11Device* device, int index, uint width, uint height)
    {
        Release(_entries[index]);
        Entry? entry = TryCreate(device, index, width, height);
        _entries[index] = entry ?? new Entry(_textures.Length);
        return entry != null;
    }

    private Entry? TryCreate(ID3D11Device* device, int index, uint width, uint height)
    {
        var entry = new Entry(_textures.Length) { Width = width, Height = height };
        for (int texture = 0; texture < _textures.Length; texture++)
        {
            if (!TryCreateTexture(device, entry, index, texture))
            {
                Release(entry);
                return null;
            }
        }

        _logger.Info($"[mirror-pool] {_name}: entry {index} created at {width}x{height}");
        return entry;
    }

    private bool TryCreateTexture(ID3D11Device* device, Entry entry, int index, int texture)
    {
        MirrorPoolTexture kind = _textures[texture];
        string sharedName = $"{kind.NameBase}{FfxSession.Id}_{index}";

        ID3D11Texture2D* created = GpuTexture.Create(
            _logger, device, sharedName, entry.Width, entry.Height, kind.Format,
            D3D11_BIND_FLAG.D3D11_BIND_RENDER_TARGET | D3D11_BIND_FLAG.D3D11_BIND_SHADER_RESOURCE | kind.ExtraBinds, shared: true);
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
            GpuTexture.Release(entry.Views[texture]);
            SharedResourceHandle.Close(entry.SharedHandles[texture]);
            GpuTexture.Release(entry.Textures[texture]);
        }
    }
}
