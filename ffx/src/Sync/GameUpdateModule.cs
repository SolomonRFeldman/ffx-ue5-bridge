using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Marks where FFX's update ends, after every mod's handlers. Fahrenheit's own module loads last, so its hook on
// Sg_MainLoop, which raises PreUpdate and PostUpdate, is outside any of ours there.
[FhLoad(FhGameId.FFX)]
public sealed class GameUpdateModule : FhModule
{
    // Bot: FUN_0042fa00, which advances the application's clock: PApplication's tick calls it, and nothing else does, right
    // after FUN_00822840 has run Sg_MainLoop until FFX caught up. That one can't be hooked itself: its loop jumps back into
    // the bytes a hook replaces.
    private const nint OffsetAdvanceClock = 0x2FA00;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_AdvanceClock(nint application);

    private readonly CachedCall<d_AdvanceClock> _advanceClock = CachedCall<d_AdvanceClock>.InFfx(OffsetAdvanceClock);

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (!_advanceClock.Hook(this, h_advance_clock))
            _logger.Error("Failed to hook the end of FFX's update; UE5 gets each one a whole step late.");
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(_ => GameUpdate.MarkUpdated());
        return true;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_advance_clock(nint application)
    {
        GameUpdate.EndStep();
        _advanceClock.Next(application);
    }
}
