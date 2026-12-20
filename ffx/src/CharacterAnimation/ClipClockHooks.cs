using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Position and Step are clip frames << 8. Step is what FFX's clock moved after decoding, so it carries the
// actor's speed: haste, slow, petrify and stop (actor+0x750, set by battle in FUN_0078ac20), and the clip's own.
internal readonly record struct ActorClipFrame(int Slot, int Position, int Step);

// Bot: Hooks FFX's per-actor animation update, FUN_00838c90(actor, decode), and the clip decode it runs once inside it,
// FUN_008393c0(actor), its only caller; both verified cdecl. The decode reads the clip at the clock actor+0x740 after
// the update's wrap and clip starts, and the update then advances that clock by its step. Game thread.
internal sealed unsafe class ClipClockHooks
{
    private const int UpdateActorRva = 0x438C90;
    private const int DecodeClipRva  = 0x4393C0;
    private const int ClockOffset    = 0x740;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_UpdateActor(nint actor, int decode);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_DecodeClip(nint actor);

    private readonly CachedCall<d_UpdateActor> _updateActor = CachedCall<d_UpdateActor>.InFfx(UpdateActorRva);
    private readonly CachedCall<d_DecodeClip>  _decodeClip  = CachedCall<d_DecodeClip>.InFfx(DecodeClipRva);

    private readonly FhLogger               _logger;
    private readonly Action<ActorClipFrame> _onClipFrame;

    private int? _decodedPosition;

    public ClipClockHooks(FhLogger logger, Action<ActorClipFrame> onClipFrame)
    {
        _logger      = logger;
        _onClipFrame = onClipFrame;
    }

    public bool Install(FhModule owner)
    {
        bool hooked = _updateActor.Hook(owner, h_update_actor) && _decodeClip.Hook(owner, h_decode_clip);
        if (!hooked) _logger.Error("[clip-clock] hooking FUN_00838c90 or FUN_008393c0 failed");
        return hooked;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_update_actor(nint actor, int decode)
    {
        _decodedPosition = null;
        _updateActor.Next(actor, decode);
        if (_decodedPosition is not int position) return;

        int clock = *(int*)(actor + ClockOffset);
        _onClipFrame(new ActorClipFrame(ActorArray.SlotOf(actor), position, clock - position));
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_decode_clip(nint actor)
    {
        _decodedPosition = *(int*)(actor + ClockOffset);
        _decodeClip.Next(actor);
    }
}
