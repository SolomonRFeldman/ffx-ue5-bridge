using System;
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

// Bot: Each fp entry's live world matrix and run state. pppFpLoop computes an entry's world
// matrix (bone and map-part bindings included) into g_pppWorldMtx through FUN_00728ac0, once per frame
// for every entry it runs; FFX culls distant anonymous entries first, so an entry far from the camera
// has no matrix until FFX first runs it.
internal sealed unsafe class FieldEffectPlacement
{
    public const int Capacity = 128;

    private const nint FpPartRva       = 0x92C260;  // FpPart[Capacity], stride 0x80; +0 run state
    private const int  FpPartStride    = 0x80;
    private const nint FpBindRva       = 0x930260;  // FpBind[Capacity], stride 0x4C; +0 flags
    private const int  FpBindStride    = 0x4C;
    private const uint BindDisplayOff  = 0x10;
    private const nint WorldMatrixRva  = 0x1F0FFA0; // g_pppWorldMtx, row-vector, translation in row 3

    // Bot: FpPart+0: -0x1000 stopped, >= 0 start-delay countdown, any other negative running.
    private const int StateStopped = -0x1000;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_FpWorldMatrix(nint part, nint bind, nint entry);

    private readonly CachedCall<d_FpWorldMatrix> _worldMatrix = CachedCall<d_FpWorldMatrix>.InFfx(0x328AC0);

    private readonly FhLogger _logger;
    private readonly Matrix4x4[] _matrixByEntry = new Matrix4x4[Capacity];
    private readonly bool[] _hasMatrix = new bool[Capacity];

    public FieldEffectPlacement(FhLogger logger)
    {
        _logger = logger;
    }

    public void Install(FhModule owner)
    {
        if (!_worldMatrix.Hook(owner, h_world_matrix))
            _logger.Error("[field-effects] world matrix hook failed; field effect replacements cannot be placed.");
    }

    // Bot: Game thread, when the room changes: the last room's matrices belong to other entries.
    public void Clear() => Array.Clear(_hasMatrix);

    public bool TryGetMatrix(int entry, out Matrix4x4 matrix)
    {
        matrix = _matrixByEntry[entry];
        return _hasMatrix[entry];
    }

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
        _worldMatrix.Next(part, bind, entry);

        int index = (int)((part - (nint)FhUtil.ptr_at<byte>(FpPartRva)) / FpPartStride);
        if ((uint)index >= Capacity) return;
        _matrixByEntry[index] = *FhUtil.ptr_at<Matrix4x4>(WorldMatrixRva);
        _hasMatrix[index] = true;
    }
}
