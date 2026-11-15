using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Keeps the newest pair of points each followed effect's ribbon was stretched between. FUN_00813480(ribbon,
// start, end) adds a ribbon's newest pair of points. Its one caller is the update of ET op 0x85 (FUN_008139b0), which
// reads the points from the unit's chr's weapon actor (FUN_00795b40): the weapon effect's arguments 0x800E and 0x8001
// are its model points 14 and 1, in world space by then. Op 0x40 keeps the unit's colour at +0xC8.
internal sealed unsafe class BattleEffectTrailSampler
{
    private const nint AddRibbonSampleRva = 0x413480;
    private const int  UnitColour         = 0xC8;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_AddRibbonSample(nint ribbon, nint start, nint end);

    private readonly CachedCall<d_AddRibbonSample> _addRibbonSample = CachedCall<d_AddRibbonSample>.InFfx(AddRibbonSampleRva);

    private readonly BattleEffectRoots _roots;

    public BattleEffectTrailSampler(BattleEffectRoots roots)
    {
        _roots = roots;
    }

    public bool Install(FhModule owner) => _addRibbonSample.Hook(owner, h_add_ribbon_sample);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_add_ribbon_sample(nint ribbon, nint start, nint end)
    {
        if (_roots.TryGetRunning(out byte* unit, out BattleEffectRoot? effect))
            effect.Trail = new BattleEffectTrail(RenderSpace.FromField(*(Vector4*)start), RenderSpace.FromField(*(Vector4*)end), *(uint*)(unit + UnitColour));
        return _addRibbonSample.Next(ribbon, start, end);
    }
}
