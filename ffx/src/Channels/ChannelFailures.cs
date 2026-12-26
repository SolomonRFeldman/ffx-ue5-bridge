using System;
using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: Logs a channel's failure once, until it works again. Whatever a channel throws must end here: it would unwind into
// FFX and end the process, and FFX's 32-bit address space can run out.
internal sealed class ChannelFailures(FhLogger logger, string action)
{
    private readonly HashSet<object> _failing = [];

    public void Report(object channel, string name, Exception problem)
    {
        if (_failing.Add(channel)) logger.Error($"[channels] couldn't {action} '{name}', trying again each update: {problem}");
    }

    public void Forget(object channel) => _failing.Remove(channel);
}
