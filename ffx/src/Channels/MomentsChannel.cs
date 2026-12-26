namespace FfxUe5;

/// <summary>Bot: What happens in an update, in order, such as every hit. UE5 has them for that update alone. Game thread only.</summary>
public sealed class MomentsChannel<T> : IOutgoingChannel where T : struct
{
    private readonly ChannelSection? _section;
    private readonly ValueWriter _moments = new();
    private readonly ValueWriter _batch = new();
    private int _count;

    internal MomentsChannel(ChannelSection? section) => _section = section;

    /// <summary>Bot: Adds one to this update's.</summary>
    public void Add(T moment)
    {
        if (_section is null) return;
        ValueEncoder<T>.Write(_moments, moment);
        _count++;
    }

    void IOutgoingChannel.Flush(uint frameId)
    {
        if (_section is null) return;

        int count = _count;
        try
        {
            _batch.Reset();
            _batch.Number(count);
            _batch.Bytes(_moments.Written);
        }
        finally
        {
            // Bot: Even when there is no memory to send them, as they are this update's alone.
            _moments.Reset();
            _count = 0;
        }

        _section.EnsurePublished();
        if (count > 0) _section.Write(_batch, frameId);
    }
}
