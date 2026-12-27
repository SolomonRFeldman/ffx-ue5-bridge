using System;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: The latest value UE5 set. Game thread only.</summary>
public sealed class StateReceiver<T> where T : struct
{
    private readonly FhLogger _logger;
    private readonly string _name;
    private Action? _handlers;

    internal StateReceiver(FhLogger logger, string name)
    {
        _logger = logger;
        _name   = name;
    }

    /// <summary>
    ///     Bot: UE5 set another value, cleared it or stopped playing. Raised as FFX's next step begins, once every channel is
    ///     read, also while paused. A handler is called as it subscribes when there is a value already.
    /// </summary>
    public event Action? Changed
    {
        add
        {
            _handlers += value;
            if (Latest.HasValue) Raise(value);
        }
        remove => _handlers -= value;
    }

    internal T? Latest { get; set; }

    /// <summary>Bot: False while UE5 has set none, or isn't playing.</summary>
    public bool TryGet(out T value)
    {
        value = Latest.GetValueOrDefault();
        return Latest.HasValue;
    }

    internal void RaiseChanged() => Raise(_handlers);

    private void Raise(Action? handlers) => ChannelHandlers.Raise(handlers, handler => handler(), _logger, _name);
}

internal sealed class IncomingState<T>(FhLogger logger, string name) : IncomingChannel(logger, name, ChannelKind.State) where T : struct
{
    private Func<ValueReader, T>? _decode;
    private bool _changed;

    public StateReceiver<T> Receiver { get; } = new(logger, name);

    public override void Raise()
    {
        if (!_changed) return;

        _changed = false;
        Receiver.RaiseChanged();
    }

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
        _changed = true;
    }
}
