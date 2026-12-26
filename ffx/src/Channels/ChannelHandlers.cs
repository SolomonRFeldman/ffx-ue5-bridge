using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: Calls what subscribed to a channel. An exception would unwind into FFX and end the process, so one a handler throws
// ends here and costs no other handler its call.
internal static class ChannelHandlers
{
    public static void Raise<THandler>(THandler? handlers, Action<THandler> call, FhLogger logger, string channel) where THandler : Delegate
    {
        foreach (THandler handler in Delegate.EnumerateInvocationList(handlers))
        {
            try { call(handler); }
            catch (Exception problem) { logger.Error($"[channels] a handler of '{channel}' failed: {problem}"); }
        }
    }
}
