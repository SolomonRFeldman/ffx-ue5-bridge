using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Catches the sound effects FFX asks its sound thread for: at once by two calls (FUN_0067a440, 0067a310)
// or after a delay (FUN_0067a2f0). They can come from any thread.
internal sealed class SoundEffectStarts
{
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_Start(int id, int volume, int pan);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_StartLater(int id, int volume, int pan, int delay);

    private readonly CachedCall<d_Start>      _start         = CachedCall<d_Start>.InFfx(0x27A440);
    private readonly CachedCall<d_Start>      _startOther    = CachedCall<d_Start>.InFfx(0x27A310);
    private readonly CachedCall<d_StartLater> _startLater    = CachedCall<d_StartLater>.InFfx(0x27A2F0);

    private readonly Lock _lock = new();
    private List<SoundEffectStarted> _started = [];

    public bool Install(FhModule owner)
        => _start.Hook(owner, h_start) && _startOther.Hook(owner, h_start_other) && _startLater.Hook(owner, h_start_later);

    public List<SoundEffectStarted> TakeAll()
    {
        lock (_lock)
        {
            List<SoundEffectStarted> started = _started;
            if (started.Count > 0) _started = [];
            return started;
        }
    }

    private void Note(int id, int volume, int pan)
    {
        lock (_lock) _started.Add(new SoundEffectStarted(id, volume, pan));
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_start(int id, int volume, int pan)
    {
        _start.Next(id, volume, pan);
        Note(id, volume, pan);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_start_other(int id, int volume, int pan)
    {
        _startOther.Next(id, volume, pan);
        Note(id, volume, pan);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_start_later(int id, int volume, int pan, int delay)
    {
        _startLater.Next(id, volume, pan, delay);
        Note(id, volume, pan);
    }
}
