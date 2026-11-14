using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: A D3D11 rendering event raised by RenderingHooksModule. Subscribe in a module's init, before the device exists.
internal sealed class RenderingEvent<TArgs> where TArgs : allows ref struct
{
    private readonly List<FhEventHandler<TArgs>> _handlers = new();

    public void Subscribe(FhEventHandler<TArgs> handler) => _handlers.Add(handler);

    public void Raise(TArgs args)
    {
        foreach (FhEventHandler<TArgs> handler in _handlers) handler(args);
    }
}
