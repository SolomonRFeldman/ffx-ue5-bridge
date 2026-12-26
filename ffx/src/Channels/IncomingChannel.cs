using System;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Threading;

using Fahrenheit;

using static FfxUe5.ChannelLayout;

namespace FfxUe5;

// Bot: One channel UE5 sends, followed from play session to play session. Take gets each value once, on the game thread.
internal abstract class IncomingChannel(FhLogger logger, string name, ChannelKind kind)
{
    private const int CopyAttempts = 4;

    protected FhLogger Logger { get; } = logger;
    public    string   Name   { get; } = name;

    private GenerationalSectionReader? _section;
    private uint _followed;
    private uint _sequence;
    private uint _lookedAtRevision;
    private int  _offValue;
    private bool _shapeRead;
    private bool _matched;
    private bool _refused;

    public void Refresh(uint ue5Revision)
    {
        if (_section is null || _refused || (!_section.IsFound && _lookedAtRevision == ue5Revision)) return;

        bool open = _section.Refresh(out bool replaced);
        _lookedAtRevision = ue5Revision;
        if (!open) return;

        if (replaced) _shapeRead = false;
        if (!_shapeRead) ReadShape(_section.Current!);
        _shapeRead = true;
        if (!_refused) CopyValue(_section.Current!);
    }

    public void Follow(uint ue5Session)
    {
        if (ue5Session == _followed) return;

        _section?.Close();
        _section  = ue5Session == 0 ? null : new GenerationalSectionReader(SectionName(ue5Session, Name));
        _sequence = _lookedAtRevision = 0;
        _shapeRead = _matched = _refused = false;
        Forget();
        _followed = ue5Session;
    }

    protected abstract void MatchTo(ValueShape shape);
    protected abstract void Take(ValueReader? value, uint stamp);
    protected abstract void Forget();

    private void ReadShape(MemoryMappedViewAccessor section)
    {
        var shape = new byte[section.ReadInt32(OffShapeLength)];
        section.ReadArray(OffShape, shape, 0, shape.Length);
        _offValue = OffShape + shape.Length;
        if (_matched) return;

        try
        {
            var sent = (ChannelKind)section.ReadUInt32(OffKind);
            if (sent != kind) throw new ValueMismatchException($"it holds {sent.ToString().ToLowerInvariant()}, not {kind.ToString().ToLowerInvariant()}");
            MatchTo(ValueShape.Read(new ValueReader(shape)));
            _matched = true;
        }
        catch (Exception problem) when (problem is ValueMismatchException or InvalidDataException)
        {
            Refuse(problem.Message);
        }
    }

    private void CopyValue(MemoryMappedViewAccessor section)
    {
        for (int attempt = 0; attempt < CopyAttempts; attempt++)
        {
            uint before = section.ReadUInt32(OffSequence);
            if (before == _sequence) return;
            if ((before & 1) != 0) continue;

            Thread.MemoryBarrier();
            uint length = section.ReadUInt32(OffLength);
            uint stamp  = section.ReadUInt32(OffStamp);
            byte[] value = length == NoValue ? [] : new byte[length];
            section.ReadArray(_offValue, value, 0, value.Length);
            Thread.MemoryBarrier();
            if (section.ReadUInt32(OffSequence) != before) continue;

            try { Take(length == NoValue ? null : new ValueReader(value), stamp); }
            catch (InvalidDataException problem) { Refuse(problem.Message); }
            _sequence = before;
            return;
        }
    }

    private void Refuse(string reason)
    {
        _refused = true;
        Forget();
        Logger.Error($"[channels] can't read '{Name}' from UE5: {reason}");
    }
}
