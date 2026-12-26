using System;

namespace FfxUe5;

internal interface IOutgoingChannel
{
    // Bot: Game thread, once every mod has run its part of the update.
    void Flush(uint frameId);
}

/// <summary>Bot: The latest value of something, such as the battle or the room. Game thread only.</summary>
public sealed class StateChannel<T> : IOutgoingChannel where T : struct
{
    private readonly ChannelSection? _section;
    private ValueWriter _next = new();
    private ValueWriter _sent = new();
    private T?   _latest;
    private bool _touched;
    private bool _holdsValue;

    internal StateChannel(ChannelSection? section) => _section = section;

    /// <summary>Bot: Sets the value UE5 has from this update on. Call it every update: it crosses only when it differs. Leave its lists and arrays as they are until the update ends.</summary>
    public void Set(T value)
    {
        _latest  = value;
        _touched = true;
    }

    /// <summary>Bot: There is no value any more: UE5's GetState returns false until the next Set.</summary>
    public void Clear()
    {
        _latest  = null;
        _touched = true;
    }

    void IOutgoingChannel.Flush(uint frameId)
    {
        if (_section is null) return;

        _section.EnsurePublished();
        if (!_touched) return;

        Send(_section);
        _touched = false;
    }

    private void Send(ChannelSection section)
    {
        if (_latest is not T value)
        {
            if (_holdsValue) section.Clear();
            _holdsValue = false;
            return;
        }

        _next.Reset();
        ValueEncoder<T>.Write(_next, value);
        if (_holdsValue && _next.Written.SequenceEqual(_sent.Written)) return;

        section.Write(_next, 0);
        _holdsValue = true;
        (_next, _sent) = (_sent, _next);
    }
}
