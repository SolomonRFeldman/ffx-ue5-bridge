using System;

namespace FfxUe5;

/// <summary>Bot: The latest value of something, such as the battle or the room. Game thread only.</summary>
public sealed class StateSender<T> : IOutgoingChannel where T : struct
{
    private readonly ChannelSectionWriter? _section;
    private ValueWriter _next = new();
    private ValueWriter _sent = new();
    private bool _hasNext;
    private bool _touched;
    private bool _holdsValue;

    internal StateSender(ChannelSectionWriter? section) => _section = section;

    /// <summary>Bot: Sets the value UE5 has from this update on. Call it every update: it crosses only when it differs.</summary>
    public void Set(T value)
    {
        if (_section is null || !_section.IsOnGameThread()) return;

        _touched = false;
        _next.Reset();
        ValueEncoder<T>.Write(_next, value);
        _hasNext = true;
        _touched = true;
    }

    /// <summary>Bot: There is no value any more: UE5's TryGet returns false until the next Set.</summary>
    public void Clear()
    {
        if (_section is null || !_section.IsOnGameThread()) return;

        _hasNext = false;
        _touched = true;
    }

    void IOutgoingChannel.Flush(uint send)
    {
        if (_section is null) return;

        _section.EnsurePublished();
        if (!_touched) return;

        Send(_section);
        _touched = false;
    }

    private void Send(ChannelSectionWriter section)
    {
        if (!_hasNext)
        {
            if (_holdsValue) section.Clear();
            _holdsValue = false;
            return;
        }

        if (_holdsValue && _next.Written.SequenceEqual(_sent.Written)) return;

        section.Write(_next);
        _holdsValue = true;
        (_next, _sent) = (_sent, _next);
    }
}
