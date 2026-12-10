using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.Atel;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: The script call that starts a babble: the event or battle whose script makes it, and the call's offset in that
// script's code. Fixed data on disc, so the same stretch of babble has the same site every time.
internal readonly record struct BabbleSite(string Script, int Offset);

internal readonly record struct BabbleStart(int Slot, BabbleSite Site);

// Bot: Hooks FFX's talking flag setter, FUN_00834770(actor, value), and the script commands that turn it on: Ch_076 on
// the script's own actor, Ch_07E on another, and battle's Btl_110 and Btl_122. A command reads its site before it runs,
// while its thread still stands on the call. Verified cdecl. Game thread.
internal sealed unsafe class BabbleStartHooks
{
    private const int SetTalkingRva = 0x434770;

    // Bot: A command's storage argument is its script thread's thread_local_storage.
    private const int ThreadStorageOffset = 0x2C;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_SetTalking(nint actor, byte value);

    private readonly CachedCall<d_SetTalking>     _setTalking = CachedCall<d_SetTalking>.InFfx(SetTalkingRva);
    private readonly CachedCall<FhCall.d_CT_RetI> _ch076      = new(() => FfxCall.AtelFn_Ch_076_RetI);
    private readonly CachedCall<FhCall.d_CT_RetI> _ch07E      = new(() => FfxCall.AtelFn_Ch_07E_RetI);
    private readonly CachedCall<FhCall.d_CT_RetI> _btl110     = new(() => FfxCall.AtelFn_Btl_110_RetI);
    private readonly CachedCall<FhCall.d_CT_RetI> _btl122     = new(() => FfxCall.AtelFn_Btl_122_RetI);

    private readonly FhLogger            _logger;
    private readonly Action<BabbleStart> _onBabbleStart;

    private BabbleSite? _site;

    public BabbleStartHooks(FhLogger logger, Action<BabbleStart> onBabbleStart)
    {
        _logger        = logger;
        _onBabbleStart = onBabbleStart;
    }

    public bool Install(FhModule owner)
    {
        bool hooked = _setTalking.Hook(owner, h_set_talking)
                   && _ch076.Hook(owner, h_ch_076)
                   && _ch07E.Hook(owner, h_ch_07e)
                   && _btl110.Hook(owner, h_btl_110)
                   && _btl122.Hook(owner, h_btl_122);
        if (!hooked) _logger.Error("[babble] hooking FFX's talk commands failed");
        return hooked;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_set_talking(nint actor, byte value)
    {
        _setTalking.Next(actor, value);
        if (value != 0 && _site is BabbleSite site) _onBabbleStart(new BabbleStart(ActorArray.SlotOf(actor), site));
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_ch_076(AtelBasicWorker* work, int* storage, AtelStack* stack) => RunAtSite(_ch076, work, storage, stack);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_ch_07e(AtelBasicWorker* work, int* storage, AtelStack* stack) => RunAtSite(_ch07E, work, storage, stack);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_btl_110(AtelBasicWorker* work, int* storage, AtelStack* stack) => RunAtSite(_btl110, work, storage, stack);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_btl_122(AtelBasicWorker* work, int* storage, AtelStack* stack) => RunAtSite(_btl122, work, storage, stack);

    private int RunAtSite(CachedCall<FhCall.d_CT_RetI> command, AtelBasicWorker* work, int* storage, AtelStack* stack)
    {
        _site = SiteOf(work, storage);
        int result = command.Next(work, storage, stack);
        _site = null;
        return result;
    }

    private static BabbleSite SiteOf(AtelBasicWorker* work, int* storage)
    {
        var  thread = (AtelWorkThread*)((byte*)storage - ThreadStorageOffset);
        nint script = (nint)work->script_chunk;
        return new BabbleSite(Marshal.PtrToStringAnsi(script + (nint)work->script_chunk->offset_name)!, work->pc_of(thread));
    }
}
