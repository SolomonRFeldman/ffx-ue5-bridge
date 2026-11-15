using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: A function a hot path calls, or hooks and calls on into. Making an FhCallHandle resolves its address and takes
// Fahrenheit's call-table lock (about 3 us), so each delegate is resolved on first use and kept: a function's address
// never moves, and a hook's next link is fixed once installed.
internal sealed class CachedCall<T> where T : Delegate
{
    private readonly Func<FhCallHandle<T>> _handle;
    private T? _hook;
    private T? _function;
    private T? _next;

    public CachedCall(Func<FhCallHandle<T>> handle)
    {
        _handle = handle;
    }

    public static CachedCall<T> InFfx(nint rva) => new(() => new FhCallHandle<T>(new FhCallLocation("FFX.exe", rva)));

    // Bot: The whole chain, every hook included.
    public T Function => _function ??= _handle().fnptr!;

    // Bot: The chain after the hook Hook installed.
    public T Next => _next ??= _handle().chain_from(_hook!).fnptr!;

    public bool Hook(FhModule owner, T hook)
    {
        _hook = hook;
        return _handle().hook(owner, hook);
    }
}
