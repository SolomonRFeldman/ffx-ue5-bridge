using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: Hands each message UE5 sends to this FFX to its handler, in order. An exception would unwind into FFX and end the
// process, so one a handler throws costs only its message.
internal sealed class IncomingMessages<T>(FhLogger logger, string name, uint ffxSession, Action<T> handler)
    : IncomingChannel(logger, name, ChannelKind.Messages) where T : struct
{
    private Func<ValueReader, T>? _decode;

    protected override void MatchTo(ValueShape shape) => _decode = ValueDecoder.For<T>(shape);

    protected override void Take(ValueReader? value, uint stamp)
    {
        if (value is null || stamp != ffxSession) return;
        foreach (T message in value.Elements(_decode!)) Handle(message);
    }

    protected override void Forget() { }

    private void Handle(T message)
    {
        try { handler(message); }
        catch (Exception problem) { Logger.Error($"[channels] the handler of '{Name}' failed on a message: {problem}"); }
    }
}
