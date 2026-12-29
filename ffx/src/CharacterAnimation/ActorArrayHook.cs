using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Numbers the actor arrays FFX allocates, one for each room it enters (FUN_00825670).
internal sealed class ActorArrayHook
{
    private const nint AllocateRva = 0x425670;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_Allocate(int count);

    private readonly CachedCall<d_Allocate> _allocate = CachedCall<d_Allocate>.InFfx(AllocateRva);

    private readonly FhLogger _logger;

    public ActorArrayHook(FhLogger logger)
    {
        _logger = logger;
    }

    public bool Install(FhModule owner)
    {
        if (_allocate.Hook(owner, h_allocate)) return true;
        _logger.Error("[actors] FUN_00825670 hook failed");
        return false;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_allocate(int count)
    {
        ActorArray.Number++;
        _allocate.Next(count);
    }
}
