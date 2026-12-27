using System;
using System.IO;
using System.Threading;

using Fahrenheit;

using static FfxUe5.ChannelLayout;

namespace FfxUe5;

// Bot: One channel's shared memory as its sender writes it. A value is written in place while it fits; one that doesn't gets a new
// section with room for twice its size.
internal sealed class ChannelSectionWriter
{
    private readonly FhLogger _logger;
    private readonly string _name;
    private readonly Action _announce;
    private readonly GenerationalSection _section;
    private readonly ChannelKind _kind;
    private readonly byte[] _shape;
    private int  _capacity = -1;
    private uint _sequence;
    private bool _misused;

    public ChannelSectionWriter(FhLogger logger, uint session, string name, ChannelKind kind, ValueShape shape, Action announce)
    {
        var writer = new ValueWriter();
        shape.Write(writer);
        _shape   = writer.Written.ToArray();
        _kind    = kind;
        _logger   = logger;
        _name     = name;
        _announce = announce;
        _section  = new GenerationalSection(SectionName(session, name), ChannelLayout.Version);
    }

    // Bot: False, with an error in the log, from any other thread, as FFX sends what it is given from its own.
    public bool IsOnGameThread()
    {
        if (GameThread.IsCurrent) return true;

        if (!_misused) _logger.Error($"[channels] '{_name}' was used off FFX's game thread, as from a draw hook, and ignored it: {Environment.StackTrace}");
        _misused = true;
        return false;
    }

    // Bot: Before each send. Makes the channel's memory and tells the receiver of it, the first time there is room.
    public void EnsurePublished()
    {
        if (_capacity >= 0) return;

        if (!_section.IsOpen) _section.Open(_logger);
        if (!_section.IsOpen) throw new IOException("no room for its shared memory");
        Clear();
        _announce();
    }

    public void Clear() => Write([], 0, NoValue, 0, 0);

    public void Write(ValueWriter value, uint send = 0, uint receiver = 0) => Write(value.Buffer, value.Length, (uint)value.Length, send, receiver);

    private void Write(byte[] value, int count, uint length, uint send, uint receiver)
    {
        bool grows = count > _capacity;
        if (grows)
        {
            _section.Replace(OffShape + _shape.Length + count * 2);
            _capacity = count * 2;
        }

        _section.WriteUInt32(OffSequence, ++_sequence);
        Thread.MemoryBarrier();
        if (grows)
        {
            _section.WriteUInt32(OffKind, (uint)_kind);
            _section.WriteUInt32(OffShapeLength, (uint)_shape.Length);
            _section.WriteBytes(OffShape, _shape, _shape.Length);
        }
        _section.WriteUInt32(OffLength, length);
        _section.WriteUInt32(OffSend, send);
        _section.WriteUInt32(OffReceiver, receiver);
        if (count > 0) _section.WriteBytes(OffShape + _shape.Length, value, count);
        Thread.MemoryBarrier();
        _section.WriteUInt32(OffSequence, ++_sequence);
        if (grows) _section.Publish();
    }
}
