using System;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: A named shared memory section shared with the plugin's FFXSharedMemoryChannel.h; both sides
// create-or-open it.
internal sealed class SharedMemoryChannel
{
    private MemoryMappedFile?         _mmf;
    private MemoryMappedViewAccessor? _accessor;

    public bool IsOpen => _accessor is not null;

    public void Open(string name, int size, MemoryMappedFileAccess access, FhLogger logger)
    {
        try
        {
            _mmf      = MemoryMappedFile.CreateOrOpen(name, size);
            _accessor = _mmf.CreateViewAccessor(0, size, access);
        }
        catch (Exception ex)
        {
            logger.Warning($"SharedMemoryChannel::Open - failed to open {name}: {ex.Message}");
            _mmf?.Dispose();
            _mmf = null;
        }
    }

    public uint ReadUInt32(int offset) => _accessor?.ReadUInt32(offset) ?? 0;

    public ushort ReadUInt16(int offset) => _accessor?.ReadUInt16(offset) ?? 0;

    public float ReadSingle(int offset) => _accessor?.ReadSingle(offset) ?? 0;

    public int ReadBytes(int offset, byte[] destination, int count)
        => _accessor?.ReadArray(offset, destination, 0, count) ?? 0;

    public void WriteByte(int offset, byte value) => _accessor?.Write(offset, value);

    public void WriteInt16(int offset, short value) => _accessor?.Write(offset, value);

    public void WriteUInt16(int offset, ushort value) => _accessor?.Write(offset, value);

    public void WriteUInt32(int offset, uint value) => _accessor?.Write(offset, value);

    public void WriteSingle(int offset, float value) => _accessor?.Write(offset, value);

    public void WriteStruct<T>(int offset, ref T value) where T : struct => _accessor?.Write(offset, ref value);

    public void WriteBytes(int offset, byte[] data, int count) => _accessor?.WriteArray(offset, data, 0, count);
}
