using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Render thread. Phyre replays a dynamic mesh segment through FUN_00498500, which issues its
// DrawIndexed synchronously inside the call; for VFX geometry the mesh instance (vtable 0xB44128) holds
// the owning VFXDynamicGeometry (vtable 0xB47E40) at +0xC. The owner is scoped for the duration of the
// call, so the nested DrawIndexed capture can ask whether its draw belongs to a suppressed effect, or to a level effect on an
// actor's bone.
internal sealed unsafe class EffectDrawScope
{
    private const nint RenderSegmentRva        = 0x098500;
    private const nint DynamicMeshInstanceVtbl = 0x744128;
    private const nint VfxGeometryVtbl         = 0x747E40;
    private const int  InstanceGeometryOffset  = 0xC;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_RenderSegment(
        nint self, nint context, nint meshInstance, nint segment, nint streams, nint indexBlock, uint flag);

    private readonly CachedCall<d_RenderSegment> _renderSegment = CachedCall<d_RenderSegment>.InFfx(RenderSegmentRva);

    [ThreadStatic] private static bool _drawSuppressed;
    [ThreadStatic] private static int? _entryOnBone;

    private readonly FhLogger _logger;
    private readonly EffectOwnership _ownership;
    private readonly LevelEffectPlacement _placement;
    private readonly LevelEffectSuppression _levelEffects;
    private readonly SpellSuppression _spells;
    private readonly BattleEffectSuppression _battleEffects;

    private nint _imageBase;

    public EffectDrawScope(FhLogger logger, EffectOwnership ownership, LevelEffectPlacement placement, LevelEffectSuppression levelEffects,
                           SpellSuppression spells, BattleEffectSuppression battleEffects)
    {
        _logger        = logger;
        _ownership     = ownership;
        _placement     = placement;
        _levelEffects  = levelEffects;
        _spells        = spells;
        _battleEffects = battleEffects;
    }

    public bool CurrentDrawSuppressed => _drawSuppressed;

    // Bot: The fp entry the current draw belongs to, where FFX has that one on an actor's bone.
    public int? CurrentEntryOnBone => _entryOnBone;

    public void Install(FhModule owner)
    {
        _imageBase = (nint)FhUtil.ptr_at<byte>(0);
        if (!_renderSegment.Hook(owner, h_render_segment))
            _logger.Error("[effects] segment hook failed; effects cannot be suppressed.");
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_render_segment(
        nint self, nint context, nint meshInstance, nint segment, nint streams, nint indexBlock, uint flag)
    {
        if ((_placement.AnyOnBone || _levelEffects.HasSuppressedEntries || _spells.HasRules || _battleEffects.HasRules)
            && TryGetOwner(meshInstance, out EffectOwner owner))
        {
            _drawSuppressed = IsSuppressed(owner);
            _entryOnBone = owner.Kind == EffectOwnerKind.FieldEntry && _placement.IsOnBone(owner.Id) ? owner.Id : null;
        }
        _renderSegment.Next(self, context, meshInstance, segment, streams, indexBlock, flag);
        _drawSuppressed = false;
        _entryOnBone = null;
    }

    private bool TryGetOwner(nint meshInstance, out EffectOwner owner)
    {
        owner = default;
        if (meshInstance == 0 || *(nint*)meshInstance != _imageBase + DynamicMeshInstanceVtbl) return false;

        nint geometry = *(nint*)(meshInstance + InstanceGeometryOffset);
        if (geometry == 0 || *(nint*)geometry != _imageBase + VfxGeometryVtbl) return false;

        return _ownership.TryGetOwner(geometry, out owner);
    }

    private bool IsSuppressed(EffectOwner owner) => owner.Kind switch
    {
        EffectOwnerKind.Spell        => _spells.IsSuppressed(owner.Id),
        EffectOwnerKind.BattleEffect => _battleEffects.IsSuppressed(owner.Id),
        _                            => _levelEffects.IsSuppressed(owner.Id),
    };
}
