using System;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: The latest value UE5 set, as of the update running. Game thread only.</summary>
public sealed class ReceivedState<T> where T : struct
{
    private T? _latest;

    /// <summary>
    ///     Bot: UE5 set another value, cleared it or stopped running. Raised as FFX's next step begins, also while paused.
    ///     Subscribe as the channel opens, to hear of the first value.
    /// </summary>
    public event Action? Changed;

    /// <summary>Bot: False while UE5 sets none, or isn't running.</summary>
    public bool TryGet(out T value)
    {
        value = _latest.GetValueOrDefault();
        return _latest.HasValue;
    }

    internal void Take(T? value)
    {
        if (value is null && _latest is null) return;

        _latest = value;
        Changed?.Invoke();
    }
}

// Bot: An exception would unwind into FFX and end the process, so one a Changed handler throws ends here.
internal sealed class IncomingState<T>(FhLogger logger, string name) : IncomingChannel(logger, name, ChannelKind.State) where T : struct
{
    private Func<ValueReader, T>? _decode;

    public ReceivedState<T> State { get; } = new();

    protected override void MatchTo(ValueShape shape) => _decode = ValueDecoder.For<T>(shape);
    protected override void Take(ValueReader? value, uint stamp) => HandOver(value is null ? null : _decode!(value));
    protected override void Forget() => HandOver(null);

    private void HandOver(T? value)
    {
        try { State.Take(value); }
        catch (Exception problem) { Logger.Error($"[channels] a handler of '{Name}' failed on a change: {problem}"); }
    }
}
