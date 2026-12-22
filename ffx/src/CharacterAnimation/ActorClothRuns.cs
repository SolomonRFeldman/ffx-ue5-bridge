using System.Collections.Generic;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Which actors FFX ran cloth for since the last publish. FFX's cloth solver (FUN_00822de0) decides per actor
// whether to run, from the actor's flags, the room, the wind and a few actors' special cases, and asks FUN_00824a60
// about each patch only once it runs; that call, which changes nothing, is the hook.
internal sealed class ActorClothRuns
{
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_PatchSpecialCase(nint actor, int part, int patch);

    private readonly FhLogger _logger;
    private readonly CachedCall<d_PatchSpecialCase> _patchSpecialCase = CachedCall<d_PatchSpecialCase>.InFfx(0x424A60);
    private readonly object _gate = new();
    private HashSet<nint> _ranNow = new();
    private HashSet<nint> _ranBefore = new();
    private bool _hooked;

    public ActorClothRuns(FhLogger logger)
    {
        _logger = logger;
    }

    public void Install(FhModule owner)
    {
        _hooked = _patchSpecialCase.Hook(owner, h_patch_special_case);
        if (!_hooked) _logger.Error("[cloth] FUN_00824a60 hook failed; UE5 runs cloth FFX holds still");
    }

    // Bot: Counts the publish before too, so an actor FFX updates after a publish isn't read as still.
    public bool Ran(nint actor)
    {
        if (!_hooked) return true;
        lock (_gate) return _ranNow.Contains(actor) || _ranBefore.Contains(actor);
    }

    public void NextPublish()
    {
        lock (_gate)
        {
            (_ranBefore, _ranNow) = (_ranNow, _ranBefore);
            _ranNow.Clear();
        }
    }

    private int h_patch_special_case(nint actor, int part, int patch)
    {
        lock (_gate) _ranNow.Add(actor);
        return _patchSpecialCase.Next(actor, part, patch);
    }
}
