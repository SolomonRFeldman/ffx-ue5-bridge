namespace FfxUe5;

/// <summary>Bot: What happens, in order, such as every hit. UE5 receives each once. Game thread only.</summary>
public sealed class EventSender<T> : IOutgoingChannel where T : struct
{
    private readonly ChannelSectionWriter? _section;
    private readonly RemoteEndpoint _receiver;
    private readonly ValueWriter _event = new();
    private readonly ValueWriter _pending = new();
    private readonly ValueWriter _batch = new();
    private int  _count;
    private uint _pendingFor;

    internal EventSender(ChannelSectionWriter? section, RemoteEndpoint receiver)
    {
        _section  = section;
        _receiver = receiver;
    }

    /// <summary>Bot: Sends one as this update ends. False while UE5 isn't playing or is still loading, as it would miss it.</summary>
    public bool Send(T value)
    {
        if (_section is null || !_section.IsOnGameThread() || !_receiver.IsInStep) return false;

        if (_pendingFor != _receiver.Session) Drop();
        _pendingFor = _receiver.Session;
        // Bot: Apart, so one that fails halfway leaves nothing among the others.
        _event.Reset();
        ValueEncoder<T>.Write(_event, value);
        _pending.Bytes(_event.Written);
        _count++;
        return true;
    }

    void IOutgoingChannel.Flush(uint send)
    {
        if (_section is null) return;

        _section.EnsurePublished();
        if (_pendingFor != _receiver.Session) Drop();
        if (_count == 0) return;

        _batch.Reset();
        _batch.Number(_count);
        _batch.Bytes(_pending.Written);
        _section.Write(_batch, send, _pendingFor);
        Drop();
    }

    private void Drop()
    {
        _pending.Reset();
        _count = 0;
    }
}
