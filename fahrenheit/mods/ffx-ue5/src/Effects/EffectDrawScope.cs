using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Render thread. Phyre replays a dynamic mesh segment through FUN_00498500, which issues its
// DrawIndexed synchronously inside the call; for VFX geometry the mesh instance (vtable 0xB44128) holds
// the owning VFXDynamicGeometry (vtable 0xB47E40) at +0xC. The owner is scoped for the duration of the
// call, so the nested DrawIndexed capture can ask whether its draw belongs to a suppressed effect.
internal sealed unsafe class EffectDrawScope
{
    private const nint RenderSegmentRva        = 0x098500;
    private const nint DynamicMeshInstanceVtbl = 0x744128;
    private const nint VfxGeometryVtbl         = 0x747E40;
    private const int  InstanceGeometryOffset  = 0xC;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_RenderSegment(
        nint self, nint context, nint meshInstance, nint segment, nint streams, nint indexBlock, uint flag);

    private static FhCallHandle<d_RenderSegment> RenderSegment
        => new(new FhCallLocation("FFX.exe", RenderSegmentRva));

    [ThreadStatic] private static bool _drawSuppressed;

    private readonly FhLogger _logger;
    private readonly FieldEffectOwnership _ownership;
    private readonly FieldEffectSuppression _suppression;

    private nint _imageBase;

    public EffectDrawScope(FhLogger logger, FieldEffectOwnership ownership, FieldEffectSuppression suppression)
    {
        _logger      = logger;
        _ownership   = ownership;
        _suppression = suppression;
    }

    public bool CurrentDrawSuppressed => _drawSuppressed;

    public void Install(FhModule owner)
    {
        _imageBase = (nint)FhUtil.ptr_at<byte>(0);
        if (!RenderSegment.hook(owner, h_render_segment))
            _logger.Error("[field-effects] segment hook failed; field effects cannot be suppressed.");
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_render_segment(
        nint self, nint context, nint meshInstance, nint segment, nint streams, nint indexBlock, uint flag)
    {
        _drawSuppressed = _suppression.HasSuppressedEntries && BelongsToSuppressedFieldEffect(meshInstance);
        RenderSegment.chain_from(h_render_segment).fnptr!(self, context, meshInstance, segment, streams, indexBlock, flag);
        _drawSuppressed = false;
    }

    private bool BelongsToSuppressedFieldEffect(nint meshInstance)
    {
        if (meshInstance == 0 || *(nint*)meshInstance != _imageBase + DynamicMeshInstanceVtbl) return false;

        nint geometry = *(nint*)(meshInstance + InstanceGeometryOffset);
        if (geometry == 0 || *(nint*)geometry != _imageBase + VfxGeometryVtbl) return false;

        return _ownership.TryGetEntry(geometry, out int entry) && _suppression.IsSuppressed(entry);
    }
}
