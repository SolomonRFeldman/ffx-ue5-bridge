using System;
using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

internal enum LevelEffectRunState : byte
{
    Stopped = 0,
    Waiting = 1,
    Running = 2,
    Hidden  = 3,
}

// Bot: Each fp entry's live world matrix and run state. pppFpLoop computes an entry's world
// matrix (bone and map-part bindings included) into g_pppWorldMtx through FUN_00728ac0, once per frame
// for every entry it runs; FFX culls distant anonymous entries first, so an entry far from the camera
// has no matrix until FFX first runs it. The bone of an entry bound to one is read as FFX places the entry on it.
internal sealed unsafe class LevelEffectPlacement
{
    public const int Capacity = 128;

    private const nint FpPartRva       = 0x92C260;  // FpPart[Capacity], stride 0x80; +0 run state
    private const int  FpPartStride    = 0x80;
    private const nint FpBindRva       = 0x930260;  // FpBind[Capacity], stride 0x4C; +0 flags
    private const int  FpBindStride    = 0x4C;
    private const uint BindDisplayOff  = 0x10;

    // Bot: FUN_00728ac0: flag 1 binds the entry to a bone of an actor, FpBind+4 the actor, +8 the bone
    // (FUN_00833c30); flags 2 and 8 bind it to a map group or part instead.
    private const uint BindActorBone   = 0x1;
    private const int  BindActor       = 0x4;
    private const int  BindBone        = 0x8;
    private const nint WorldMatrixRva  = 0x1F0FFA0; // g_pppWorldMtx, row-vector, translation in row 3

    // Bot: FpPart+0: -0x1000 stopped, >= 0 start-delay countdown, any other negative running.
    private const int StateStopped = -0x1000;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_FpWorldMatrix(nint part, nint bind, nint entry);

    // Bot: FUN_00833c30: a bone's matrix in field space, its axes a thousandth of their length.
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_ReadBone(nint actor, int bone, Matrix4x4* matrix);

    private const nint  ReadBoneRva   = 0x433C30;
    private const float BoneAxisScale = 1000.0f;

    private readonly CachedCall<d_FpWorldMatrix> _worldMatrix = CachedCall<d_FpWorldMatrix>.InFfx(0x328AC0);
    private readonly CachedCall<d_ReadBone> _readBone = CachedCall<d_ReadBone>.InFfx(ReadBoneRva);

    private readonly FhLogger _logger;
    private readonly Matrix4x4[] _matrixByEntry = new Matrix4x4[Capacity];
    private readonly bool[] _hasMatrix = new bool[Capacity];
    private readonly Matrix4x4[] _boneByEntry = new Matrix4x4[Capacity];
    private readonly bool[] _onBone = new bool[Capacity];
    private volatile bool _anyOnBone;

    public LevelEffectPlacement(FhLogger logger)
    {
        _logger = logger;
    }

    public void Install(FhModule owner)
    {
        if (!_worldMatrix.Hook(owner, h_world_matrix))
            _logger.Error("[level-effects] world matrix hook failed; level effect replacements cannot be placed.");
    }

    // Bot: Game thread, when the room changes: the last room's matrices belong to other entries.
    public void Clear()
    {
        Array.Clear(_hasMatrix);
        Array.Clear(_onBone);
        _anyOnBone = false;
    }

    // Bot: Any thread.
    public bool AnyOnBone => _anyOnBone;

    // Bot: Any thread: whether FFX last placed the entry on an actor's bone.
    public bool IsOnBone(int entry) => Volatile.Read(ref _onBone[entry]);

    // Bot: Game thread: that bone, in field space, as FFX last placed the entry on it.
    public bool TryGetBone(int entry, out Matrix4x4 bone)
    {
        bone = _boneByEntry[entry];
        return _onBone[entry];
    }

    public bool TryGetMatrix(int entry, out Matrix4x4 matrix)
    {
        matrix = _matrixByEntry[entry];
        return _hasMatrix[entry];
    }

    public static LevelEffectRunState ReadRunState(int entry)
    {
        if ((*FhUtil.ptr_at<uint>(FpBindRva + entry * FpBindStride) & BindDisplayOff) != 0) return LevelEffectRunState.Hidden;

        int state = *FhUtil.ptr_at<int>(FpPartRva + entry * FpPartStride);
        if (state == StateStopped) return LevelEffectRunState.Stopped;
        return state >= 0 ? LevelEffectRunState.Waiting : LevelEffectRunState.Running;
    }

    // Bot: The actor and bone the entry is bound to, or false when it is bound to none.
    public static bool TryReadBoundActor(int entry, out nint actor, out int bone)
    {
        byte* bind = FhUtil.ptr_at<byte>(FpBindRva + entry * FpBindStride);
        actor = *(nint*)(bind + BindActor);
        bone  = *(int*)(bind + BindBone);
        return (*(uint*)bind & BindActorBone) != 0 && actor != 0;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_world_matrix(nint part, nint bind, nint entry)
    {
        _worldMatrix.Next(part, bind, entry);

        int index = (int)((part - (nint)FhUtil.ptr_at<byte>(FpPartRva)) / FpPartStride);
        if ((uint)index >= Capacity) return;
        _matrixByEntry[index] = *FhUtil.ptr_at<Matrix4x4>(WorldMatrixRva);
        _hasMatrix[index] = true;
        ReadBone(index);
    }

    private void ReadBone(int entry)
    {
        bool onBone = TryReadBoundActor(entry, out nint actor, out int bone) && ActorArray.Holds(actor);
        if (onBone)
        {
            Matrix4x4 matrix = Matrix4x4.Identity;
            _readBone.Function(actor, bone, &matrix);
            _boneByEntry[entry] = Matrix4x4.CreateScale(BoneAxisScale) * matrix;
        }
        if (_onBone[entry] == onBone) return;

        Volatile.Write(ref _onBone[entry], onBone);
        _anyOnBone = Array.IndexOf(_onBone, true) >= 0;
    }
}
