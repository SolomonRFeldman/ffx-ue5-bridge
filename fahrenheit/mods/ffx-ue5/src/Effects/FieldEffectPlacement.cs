using System.Collections.Generic;
using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

internal enum FieldEffectRunState : byte
{
    Stopped = 0,
    Waiting = 1,
    Running = 2,
    Hidden  = 3,
}

// Bot: Each tracked fp entry's live world matrix and run state. pppFpLoop computes an entry's world
// matrix (bone and map-part bindings included) into g_pppWorldMtx through FUN_00728ac0, once per frame
// for every entry it runs; FFX culls distant anonymous entries first, so an entry far from the camera
// has no matrix until FFX first runs it.
internal sealed unsafe class FieldEffectPlacement
{
    private const nint FpPartRva       = 0x92C260;  // FpPart[128], stride 0x80; +0 run state
    private const int  FpPartStride    = 0x80;
    private const nint FpBindRva       = 0x930260;  // FpBind[128], stride 0x4C; +0 flags
    private const int  FpBindStride    = 0x4C;
    private const uint BindDisplayOff  = 0x10;
    private const nint WorldMatrixRva  = 0x1F0FFA0; // g_pppWorldMtx, row-vector, translation in row 3

    // Bot: FpPart+0: -0x1000 stopped, >= 0 start-delay countdown, any other negative running.
    private const int StateStopped = -0x1000;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_FpWorldMatrix(nint part, nint bind, nint entry);

    private static FhCallHandle<d_FpWorldMatrix> WorldMatrix => new(new FhCallLocation("FFX.exe", 0x328AC0));

    // Bot: Resolved on first use: an FhCallHandle resolves its address and takes Fahrenheit's call-table lock each
    // time one is made, which costs more than these per-frame calls. A hook's next link is fixed once installed.
    private d_FpWorldMatrix? _nextWorldMatrix;

    private readonly FhLogger _logger;
    private readonly Dictionary<int, Matrix4x4> _matrixByEntry = new();

    private IReadOnlySet<int> _tracked = new HashSet<int>();

    public FieldEffectPlacement(FhLogger logger)
    {
        _logger = logger;
    }

    public void Install(FhModule owner)
    {
        if (!WorldMatrix.hook(owner, h_world_matrix))
            _logger.Error("[field-effects] world matrix hook failed; field effect replacements cannot be placed.");
    }

    // Bot: Game thread. A new set means a new room or new rules; matrices from before are dropped.
    public void Track(IReadOnlySet<int> entries)
    {
        if (ReferenceEquals(entries, _tracked)) return;
        _tracked = entries;
        _matrixByEntry.Clear();
    }

    public bool TryGetMatrix(int entry, out Matrix4x4 matrix) => _matrixByEntry.TryGetValue(entry, out matrix);

    public static FieldEffectRunState ReadRunState(int entry)
    {
        if ((*FhUtil.ptr_at<uint>(FpBindRva + entry * FpBindStride) & BindDisplayOff) != 0) return FieldEffectRunState.Hidden;

        int state = *FhUtil.ptr_at<int>(FpPartRva + entry * FpPartStride);
        if (state == StateStopped) return FieldEffectRunState.Stopped;
        return state >= 0 ? FieldEffectRunState.Waiting : FieldEffectRunState.Running;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_world_matrix(nint part, nint bind, nint entry)
    {
        (_nextWorldMatrix ??= WorldMatrix.chain_from(h_world_matrix).fnptr!)(part, bind, entry);

        if (_tracked.Count == 0) return;
        int index = (int)((part - (nint)FhUtil.ptr_at<byte>(FpPartRva)) / FpPartStride);
        if (_tracked.Contains(index)) _matrixByEntry[index] = *FhUtil.ptr_at<Matrix4x4>(WorldMatrixRva);
    }
}
