using System;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: The latest value UE5 set, as of the update running. Game thread only.</summary>
public sealed class ReceivedState<T> where T : struct
{
    internal T? Latest { get; set; }

    /// <summary>Bot: False while UE5 sets none, or isn't running.</summary>
    public bool TryGet(out T value)
    {
        value = Latest.GetValueOrDefault();
        return Latest.HasValue;
    }
}

internal sealed class IncomingState<T>(FhLogger logger, string name) : IncomingChannel(logger, name, ChannelKind.State) where T : struct
{
    private Func<ValueReader, T>? _decode;

    public ReceivedState<T> State { get; } = new();

    protected override void MatchTo(ValueShape shape) => _decode = ValueDecoder.For<T>(shape);
    protected override void Take(ValueReader? value, uint stamp) => State.Latest = value is null ? null : _decode!(value);
    protected override void Forget() => State.Latest = null;
}
