using System;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

internal readonly record struct ActorClipStart(int Slot, ushort ModelId, int MotionId, string BankKey, int ClipIndex, MotionPlace Place, bool StartsMotion,
                                               int StartFrame, int EndFrame, short LoopMode, short BlendFrames);

// Bot: The motion set-motion (FUN_00837ac0) recorded on an actor, read from actor+0x70C.
[StructLayout(LayoutKind.Explicit, Size = 0x24)]
internal readonly struct ActorMotionState
{
    public const int ActorOffset = 0x70C;

    [FieldOffset(0x00)] public readonly nint Sequence; // actor+0x70C, the motion's sequence entry
    [FieldOffset(0x04)] public readonly nint Mseq;     // actor+0x710
    [FieldOffset(0x20)] public readonly int  MotionId; // actor+0x72C, model << 16 | sequence id
}

// Bot: The per-actor clip state FUN_00839b80 leaves behind, read from actor+0x718. Frames are << 8.
[StructLayout(LayoutKind.Explicit, Size = 0x3E)]
internal readonly struct ActorClipState
{
    public const int ActorOffset = 0x718;

    [FieldOffset(0x00)] public readonly int   Start;          // actor+0x718
    [FieldOffset(0x04)] public readonly int   LastFrame;      // actor+0x71C, end - 1
    [FieldOffset(0x0C)] public readonly short LoopMode;       // actor+0x724, +0x726 overrides the caller's
    [FieldOffset(0x26)] public readonly byte  StartsMotion;   // actor+0x73E, 1 from set-motion until the motion's first clip has started
    [FieldOffset(0x3A)] public readonly short BlendCountdown; // actor+0x752, +0x73A or 1
}

// Bot: Hook on clip start, FUN_00839b80(actor, record, loopMode, start << 8, end << 8), verified cdecl.
// Chained first, so the reported values are the ones FFX applied. Game thread.
internal sealed unsafe class ClipStartHook
{
    private const int StartClipRva = 0x439B80;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_StartClip(nint actor, nint record, int loopMode, int start, int end);

    private static FhCallHandle<d_StartClip> Handle
        => new(new FhCallLocation("FFX.exe", StartClipRva));

    private readonly FhLogger          _logger;
    private readonly Action<ActorClipStart> _onClipStart;

    public ClipStartHook(FhLogger logger, Action<ActorClipStart> onClipStart)
    {
        _logger      = logger;
        _onClipStart = onClipStart;
    }

    public bool Install(FhModule owner)
    {
        bool hooked = Handle.hook(owner, h_start_clip);
        if (!hooked) _logger.Error("[clip-start] FUN_00839b80 hook failed");
        return hooked;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_start_clip(nint actor, nint record, int loopMode, int start, int end)
    {
        Handle.chain_from(h_start_clip).fnptr!(actor, record, loopMode, start, end);

        try
        {
            Report(actor, record);
        }
        catch (Exception ex)
        {
            _logger.Error($"[clip-start] report threw: {ex.Message}");
        }
    }

    private void Report(nint actor, nint record)
    {
        ushort          modelId = *(ushort*)actor;
        ActorMotionState motion = *(ActorMotionState*)(actor + ActorMotionState.ActorOffset);
        ActorClipState   clip   = *(ActorClipState*)(actor + ActorClipState.ActorOffset);

        RegisteredMseq bank = MotionBankReader.ReadRegistry().First(entry => entry.Mseq == motion.Mseq);

        string      bankKey   = MotionBankIdentities.Get(bank.Mgrp).KeyFor(bank.ModelId);
        int         clipIndex = MotionBankReader.FindClipIndex(motion.Mseq, record);
        MotionPlace place     = MotionTimeline.PlaceOf(motion.Mseq, MotionBankReader.ReadSequence(motion.Sequence), clipIndex);
        if (!place.IsInMotion) _logger.Warning($"[clip-start] {bankKey}/c{clipIndex} isn't a clip of motion 0x{motion.MotionId:X8}");

        _onClipStart(new ActorClipStart(ActorArray.SlotOf(actor), modelId, motion.MotionId,
                                        bankKey, clipIndex, place, clip.StartsMotion != 0,
                                        clip.Start >> 8, (clip.LastFrame + 1) >> 8, clip.LoopMode, clip.BlendCountdown));
    }
}
