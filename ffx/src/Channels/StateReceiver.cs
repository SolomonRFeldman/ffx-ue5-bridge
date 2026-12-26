using System;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: The latest value UE5 set. Game thread only.</summary>
public sealed class StateReceiver<T> where T : struct
{
    /// <summary>
    ///     Bot: UE5 set another value, cleared it or stopped playing. Raised as FFX's next step begins, also while paused.
    ///     Subscribe as the channel opens, to hear of the first value.
    /// </summary>
    public event Action? Changed;

    internal T? Latest { get; set; }
    internal Action? Handlers => Changed;

    /// <summary>Bot: False while UE5 has set none, or isn't playing.</summary>
    public bool TryGet(out T value)
    {
        value = Latest.GetValueOrDefault();
        return Latest.HasValue;
    }
}

internal sealed class IncomingState<T>(FhLogger logger, string name) : IncomingChannel(logger, name, ChannelKind.State) where T : struct
{
    private Func<ValueReader, T>? _decode;

    public StateReceiver<T> Receiver { get; } = new();

    protected override void MatchTo(ValueShape shape) => _decode = ValueDecoder.For<T>(shape);

    protected override void Receive(ChannelSectionReader section, uint lastSend)
    {
        if (!section.TryRead(out SentValue sent)) return;

        T? value = sent.Bytes is null ? null : _decode!(new ValueReader(sent.Bytes));
        section.MarkTaken(sent);
        HandOver(value);
    }

    protected override void Forget() => HandOver(null);

    private void HandOver(T? value)
    {
        if (value is null && Receiver.Latest is null) return;

        Receiver.Latest = value;
        ChannelHandlers.Raise(Receiver.Handlers, handler => handler(), Logger, Name);
    }
}
