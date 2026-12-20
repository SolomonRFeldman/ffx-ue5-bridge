using System;
using System.Collections.Concurrent;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Which model point of which actor each attached actor (a weapon in a hand) rides. FFX keeps only what the point
// resolved to as it attached (owner +0x19C, joint +0x1A0, offset +0x1A4), so the point is taken from the attach call.
// An actor whose owner has changed since is attached to nothing it recorded.
internal static unsafe class ActorAttachments
{
    private const int OwnerOffset = 0x19C;

    private static readonly ConcurrentDictionary<nint, (nint Owner, int Point)> _points = new();

    public static bool TryGet(byte* actor, out byte* owner, out int point)
    {
        owner = null;
        point = -1;
        if (!_points.TryGetValue((nint)actor, out (nint Owner, int Point) attachment)) return false;
        if (*(nint*)(actor + OwnerOffset) != attachment.Owner) return false;

        owner = (byte*)attachment.Owner;
        point = attachment.Point;
        return true;
    }

    internal static void Record(byte* actor, byte* owner, int point)
    {
        if (owner == null) _points.TryRemove((nint)actor, out _);
        else _points[(nint)actor] = ((nint)owner, point);
    }
}

// Bot: Records attachments from FUN_00832630 (cdecl: actor, owner or null to detach, point; verified at its call to
// FUN_00833A70), which FFX calls to put a weapon in a hand.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class ActorAttachmentModule : FhModule
{
    private const nint AttachRva = 0x432630;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_Attach(byte* actor, byte* owner, int point);

    private readonly CachedCall<d_Attach> _attach = CachedCall<d_Attach>.InFfx(AttachRva);

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (_attach.Hook(this, h_attach)) return true;

        _logger.Error("[actor-attachments] hooking FUN_00832630 failed; replacements can't carry what FFX attaches to them");
        return false;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_attach(byte* actor, byte* owner, int point)
    {
        _attach.Next(actor, owner, point);
        ActorAttachments.Record(actor, owner, point);
    }
}
