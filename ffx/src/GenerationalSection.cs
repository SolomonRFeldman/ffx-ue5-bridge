using System;
using System.IO.MemoryMappedFiles;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Shared memory that is replaced rather than resized, read by the plugin's FFXGenerationalSection.h. A fixed
// anchor {name} names the published section {name}_{session}_{generation}; publishing one frees the one before.
internal sealed class GenerationalSection
{
    private const int OffLayoutVersion = 0;
    private const int OffSession       = 4;
    private const int OffGeneration    = 8;
    private const int AnchorSize       = 16;

    private readonly string              _name;
    private readonly uint                _layoutVersion;
    private readonly SharedMemoryChannel _anchor = new();

    private MemoryMappedFile?         _published;
    private MemoryMappedFile?         _next;
    private MemoryMappedViewAccessor? _view;
    private uint                      _generation;

    public GenerationalSection(string name, uint layoutVersion)
    {
        _name          = name;
        _layoutVersion = layoutVersion;
    }

    public bool IsOpen  => _anchor.IsOpen;
    public uint Session { get; private set; }
    public uint Generation => _generation;

    public void Open(FhLogger logger)
    {
        _anchor.Open(_name, AnchorSize, MemoryMappedFileAccess.ReadWrite, logger);

        // Bot: Random, not the process id, which can repeat while the plugin still holds the last run's sections.
        Session = (uint)Random.Shared.NextInt64(1, 1L << 32);

        _anchor.WriteUInt32(OffGeneration, 0);
        _anchor.WriteUInt32(OffSession, Session);
        _anchor.WriteUInt32(OffLayoutVersion, _layoutVersion);
    }

    // Bot: A zeroed section of size bytes that later writes fill, unseen by the plugin until Publish.
    public void Replace(int size)
    {
        // Bot: The current section stays writable when there is no room for the next.
        MemoryMappedFile next = MemoryMappedFile.CreateNew($"{_name}_{Session}_{_generation + 1}", size);
        MemoryMappedViewAccessor view;
        try { view = next.CreateViewAccessor(0, size, MemoryMappedFileAccess.ReadWrite); }
        catch
        {
            next.Dispose();
            throw;
        }

        _view?.Dispose();
        _view = view;
        _next = next;
    }

    public void Publish()
    {
        Thread.MemoryBarrier();
        _anchor.WriteUInt32(OffGeneration, ++_generation);

        _published?.Dispose();
        _published = _next;
        _next      = null;
    }

    public void WriteByte(int offset, byte value) => _view!.Write(offset, value);

    public void WriteInt16(int offset, short value) => _view!.Write(offset, value);

    public void WriteUInt16(int offset, ushort value) => _view!.Write(offset, value);

    public void WriteUInt32(int offset, uint value) => _view!.Write(offset, value);

    public void WriteStruct<T>(int offset, ref T value) where T : struct => _view!.Write(offset, ref value);

    public void WriteBytes(int offset, byte[] data, int count) => _view!.WriteArray(offset, data, 0, count);
}
