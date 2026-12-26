using System.IO;
using System.IO.MemoryMappedFiles;

namespace FfxUe5;

// Bot: Follows shared memory the plugin's FFXGenerationalSectionWriter.h replaces rather than resizes.
internal sealed class GenerationalSectionReader(string name)
{
    private const int OffSession    = 4;
    private const int OffGeneration = 8;
    private const int AnchorSize    = 16;

    private MemoryMappedViewAccessor? _anchor;
    private uint _generation;

    public MemoryMappedViewAccessor? Current { get; private set; }

    public bool IsFound => _anchor is not null;
    public uint Session { get; private set; }

    // Bot: Maps the section the anchor names, if it is new. False while there is none.
    public bool Refresh(out bool replaced)
    {
        replaced = false;
        _anchor ??= OpenExisting(name, AnchorSize);
        if (_anchor is null) return false;

        uint generation = _anchor.ReadUInt32(OffGeneration);
        if (generation == _generation) return Current is not null;
        uint session = _anchor.ReadUInt32(OffSession);
        if (OpenExisting($"{name}_{session}_{generation}", 0) is not MemoryMappedViewAccessor next) return Current is not null;

        Current?.Dispose();
        Current     = next;
        Session     = session;
        _generation = generation;
        replaced    = true;
        return true;
    }

    public void Close()
    {
        Current?.Dispose();
        _anchor?.Dispose();
        Current = _anchor = null;
    }

    // Bot: A size of 0 maps all of it.
    public static MemoryMappedViewAccessor? OpenExisting(string section, long size)
    {
        try
        {
            using MemoryMappedFile file = MemoryMappedFile.OpenExisting(section, MemoryMappedFileRights.Read);
            return file.CreateViewAccessor(0, size, MemoryMappedFileAccess.Read);
        }
        catch (FileNotFoundException) { return null; }
    }
}
