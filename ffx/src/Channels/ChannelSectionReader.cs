using System.IO.MemoryMappedFiles;
using System.Threading;

using static FfxUe5.ChannelLayout;

namespace FfxUe5;

// Bot: A value as it was sent, with no bytes when its sender cleared it.
internal readonly record struct SentValue(byte[]? Bytes, uint Send, uint Receiver, uint Sequence);

// Bot: One channel's shared memory as its receiver reads it.
internal sealed class ChannelSectionReader(uint session, string name)
{
    private const int CopyAttempts = 4;

    private readonly GenerationalSectionReader _section = new(SectionName(session, name));
    private bool _isDescribed;
    private uint _taken;

    public bool        IsFound => _section.IsFound;
    public ChannelKind Kind  { get; private set; }
    public byte[]      Shape { get; private set; } = [];

    // Bot: False while its sender hasn't opened it.
    public bool Refresh()
    {
        if (!_section.Refresh(out bool replaced)) return false;
        if (replaced) _isDescribed = false;
        if (_isDescribed) return true;

        MemoryMappedViewAccessor section = _section.Current!;
        Kind  = (ChannelKind)section.ReadUInt32(OffKind);
        Shape = new byte[section.ReadInt32(OffShapeLength)];
        section.ReadArray(OffShape, Shape, 0, Shape.Length);
        _isDescribed = true;
        return true;
    }

    // Bot: False when nothing was sent since the value last taken.
    public bool TryRead(out SentValue sent)
    {
        sent = default;
        MemoryMappedViewAccessor section = _section.Current!;
        for (int attempt = 0; attempt < CopyAttempts; attempt++)
        {
            uint before = section.ReadUInt32(OffSequence);
            if (before == _taken) return false;
            if ((before & 1) != 0) continue;

            Thread.MemoryBarrier();
            uint length = section.ReadUInt32(OffLength);
            uint send = section.ReadUInt32(OffSend);
            uint receiver = section.ReadUInt32(OffReceiver);
            byte[]? bytes = length == NoValue ? null : new byte[length];
            if (bytes is not null) section.ReadArray(OffShape + Shape.Length, bytes, 0, bytes.Length);
            Thread.MemoryBarrier();
            if (section.ReadUInt32(OffSequence) != before) continue;

            sent = new SentValue(bytes, send, receiver, before);
            return true;
        }
        return false;
    }

    public void MarkTaken(SentValue sent) => _taken = sent.Sequence;

    public void Close() => _section.Close();
}
