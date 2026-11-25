using System;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Linq;

namespace FfxGameHarness;

// Bot: Reads one of the mod's generational sections: a fixed anchor {name} holding the layout version, session and
// generation of the published section {name}_{session}_{generation}, loaded by its layout. Loads a generation once and keeps it. Safe to
// share between threads.
internal sealed class GenerationalSectionReader<T>(string anchorName, uint[] layoutVersions, string channel,
                                                   Func<MemoryMappedViewAccessor, uint, T> load) : IDisposable where T : class
{
    private const int AnchorLayoutVersion = 0;
    private const int AnchorSession       = 4;
    private const int AnchorGeneration    = 8;
    private const int AnchorSize          = 16;

    private readonly object _lock = new();

    private MemoryMappedFile?         _anchor;
    private MemoryMappedViewAccessor? _anchorView;
    private T?                        _cached;
    private (uint Session, uint Generation) _cachedKey;

    public T Current() => CurrentKeyed().Section;

    // Bot: The section published now with a key naming its generation.
    public (string Key, T Section) CurrentKeyed()
    {
        (uint Session, uint Generation) key = Published();
        if (key.Generation == 0) throw new HarnessException($"FFX hasn't published its {channel} yet");
        return At(key) is { } section ? ($"{key.Session}_{key.Generation}", section) : CurrentKeyed();
    }

    // Bot: Whether the published section exists: only FFX keeps it open, so it goes when FFX exits.
    public bool IsLive
    {
        get
        {
            lock (_lock)
            {
                if (_anchorView == null && !OpenAnchor()) return false;
                (uint session, uint generation) = (_anchorView!.ReadUInt32(AnchorSession), _anchorView.ReadUInt32(AnchorGeneration));
                try
                {
                    using MemoryMappedFile section = MemoryMappedFile.OpenExisting($"{anchorName}_{session}_{generation}", MemoryMappedFileRights.Read);
                    return true;
                }
                catch (FileNotFoundException)
                {
                    return false;
                }
            }
        }
    }

    // Bot: The generation a snapshot names, or null when FFX has replaced it since.
    public T? At((uint Session, uint Generation) key)
    {
        lock (_lock)
        {
            if (_cached != null && key == _cachedKey) return _cached;

            try
            {
                using MemoryMappedFile section = MemoryMappedFile.OpenExisting($"{anchorName}_{key.Session}_{key.Generation}", MemoryMappedFileRights.Read);
                using MemoryMappedViewAccessor view = section.CreateViewAccessor(0, 0, MemoryMappedFileAccess.Read);
                _cached    = load(view, Layout());
                _cachedKey = key;
                return _cached;
            }
            catch (FileNotFoundException)
            {
                // Bot: FFX moves the anchor on before freeing the section it replaces.
                (uint Session, uint Generation) published = Published();
                if (published == key) throw new HarnessException($"FFX's {channel} is gone: FFX has exited");
                if (published.Session != key.Session) throw new HarnessException($"FFX restarted and hasn't published its {channel} yet");
                return null;
            }
        }
    }

    private (uint Session, uint Generation) Published()
    {
        lock (_lock)
        {
            Layout();
            return (_anchorView!.ReadUInt32(AnchorSession), _anchorView.ReadUInt32(AnchorGeneration));
        }
    }

    private uint Layout()
    {
        if (_anchorView == null && !OpenAnchor())
            throw new HarnessException($"FFX publishes no {channel}: FFX isn't running, or its mod predates the {channel} channel");

        uint layout = _anchorView!.ReadUInt32(AnchorLayoutVersion);
        if (!layoutVersions.Contains(layout))
            throw new HarnessException($"FFX's {channel} channel is layout v{layout}, the harness reads v{string.Join(", v", layoutVersions)}: merge main into the checkout FFX's mod was built in and rebuild it");
        return layout;
    }

    private bool OpenAnchor()
    {
        try
        {
            _anchor     = MemoryMappedFile.OpenExisting(anchorName, MemoryMappedFileRights.Read);
            _anchorView = _anchor.CreateViewAccessor(0, AnchorSize, MemoryMappedFileAccess.Read);
            return true;
        }
        catch (FileNotFoundException)
        {
            return false;
        }
    }

    public void Dispose()
    {
        _anchorView?.Dispose();
        _anchor?.Dispose();
    }
}
