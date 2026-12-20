using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: A unit of the yonishi ET engine's world pools, 0x100 bytes each: +0 non-zero while allocated, +0x18 the chr it
// is placed relative to (FUN_008062c0), +0x1A its id (effNo << 8 plus a serial), +0x1C its parent's pool index (0 on
// a root).
internal static class EtUnit
{
    public const int Stride    = 0x100;
    public const int AnchorChr = 0x18;
    public const int Id        = 0x1A;
    public const int Parent    = 0x1C;
}

// Bot: The ET unit being run, if any, by either per-unit pass. Both keep the unit they run at ctx+0x220 and its pool
// index at ctx+0x214. FUN_0080cc00 publishes its context in DAT_012a12fc, with a copy of the world header at
// ctx+0x300; FUN_0080bd50(world) takes its context from the top of the scratch stack, DAT_0119fe10[DAT_02332ea1].
internal sealed unsafe class EtRunningUnit
{
    private const nint MainPassContextPtrRva = 0xEA12FC;
    private const int  MainPassPoolOffset    = 0x320;
    private const nint UnitPassRva           = 0x40BD50;
    private const nint ScratchTopsRva        = 0xD9FE10;
    private const nint ScratchDepthRva       = 0x1F32EA1;
    private const int  ContextUnit           = 0x220;
    private const int  ContextIndex          = 0x214;
    private const nint WorldPtrsRva          = 0xEA40C0;
    private const int  WorldPoolOffset       = 0x20;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_UnitPass(ushort world);

    private readonly CachedCall<d_UnitPass> _unitPass = CachedCall<d_UnitPass>.InFfx(UnitPassRva);

    private nint _unitPassContext;
    private int  _unitPassWorld;

    public bool Install(FhModule owner) => _unitPass.Hook(owner, h_unit_pass);

    public bool TryGet(out byte* unit, out nint pool)
    {
        unit = null;
        pool = 0;

        nint context = FhUtil.get_at<nint>(MainPassContextPtrRva);
        if (context != 0)
        {
            pool = *(nint*)(context + MainPassPoolOffset);
        }
        else if (_unitPassContext != 0)
        {
            context = _unitPassContext;
            nint world = FhUtil.get_at<nint>(WorldPtrsRva + _unitPassWorld * 4);
            pool = world == 0 ? 0 : *(nint*)(world + WorldPoolOffset);
        }
        else
        {
            return false;
        }

        unit = *(byte**)(context + ContextUnit);
        short index = *(short*)(context + ContextIndex);
        return unit != null && pool != 0 && index >= 0 && (nint)unit == pool + index * EtUnit.Stride;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_unit_pass(ushort world)
    {
        byte depth = FhUtil.get_at<byte>(ScratchDepthRva);
        _unitPassContext = FhUtil.get_at<nint>(ScratchTopsRva + depth * 4);
        _unitPassWorld = world;
        _unitPass.Next(world);
        _unitPassContext = 0;
    }
}
