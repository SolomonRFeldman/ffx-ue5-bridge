using System;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: What happens in UE5, in order. Game thread only.</summary>
public sealed class EventReceiver<T> where T : struct
{
    /// <summary>
    ///     Bot: Raised for each one UE5 sends, as FFX's next step begins, once every channel is read, also while paused. One
    ///     sent before the channel opened isn't heard of.
    /// </summary>
    public event Action<T>? Received;

    internal Action<T>? Handlers => Received;
}

internal sealed class IncomingEvents<T>(FhLogger logger, string name, uint ownSession) : IncomingChannel(logger, name, ChannelKind.Event) where T : struct
{
    private Func<ValueReader, T>? _decode;
    private T[] _received = [];

    public EventReceiver<T> Receiver { get; } = new();

    public override void Raise()
    {
        T[] events = _received;
        _received = [];
        foreach (T each in events) ChannelHandlers.Raise(Receiver.Handlers, handler => handler(each), Logger, Name);
    }

    protected override void MatchTo(ValueShape shape) => _decode = ValueDecoder.For<T>(shape);

    protected override void Receive(ChannelSectionReader section, uint lastSend)
    {
        if (!section.TryRead(out SentValue sent)) return;

        // Bot: Those of an earlier send stay in the section until the next ones replace them.
        bool isNew = sent.Bytes is not null && sent.Send == lastSend && sent.Receiver == ownSession;
        _received = isNew ? new ValueReader(sent.Bytes).Elements(_decode!) : [];
        section.MarkTaken(sent);
    }

    protected override void Forget() => _received = [];
}
