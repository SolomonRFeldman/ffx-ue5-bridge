using System.Collections.Frozen;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

internal enum EffectOwnerKind : byte
{
    FieldEntry,
    Spell,
    BattleEffect,
}

// Bot: Id is the fp entry index for a field entry, the magic id for a spell, the packed BattleEffectKey for a
// battle effect.
internal readonly record struct EffectOwner(EffectOwnerKind Kind, int Id);

// Bot: Which field particle entry, spell or battle effect owns each Phyre VFX object. Game thread: pppFpLoop
// sets g_fpCurIndex while it runs an entry's program, the loaded magic DLL runs with the in-magic flag set, the ET
// engine runs a battle effect's units, and each creates and updates its VFX objects through
// graphicVFXCreate/graphicVFXUpdate. The map is
// published immutably for the render thread.
internal sealed unsafe class EffectOwnership
{
    private const nint FpCurrentEntryRva = 0x83A504; // g_fpCurIndex, -1 outside pppFpLoop
    private const nint InMagicCallRva    = 0xD3335C; // 1 while the loaded magic DLL runs
    private const nint LoadedMagicIdRva  = 0x864CA0;
    private const nint VfxTablePtrRva    = 0x8CCA6C; // ClassVFXRenderDataTable*

    // Bot: A VFX key owns sub-objects keyed lo + k * 10000.
    private const uint SubObjectKeyStep = 10000;
    private const uint MaxSubObjects    = 32;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_VfxCreate(uint keyLow, uint keyHigh, uint flags);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_VfxUpdate(uint keyLow, uint keyHigh);
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate nint d_VfxLookup(nint table, uint keyLow, uint keyHigh);

    private static FhCallHandle<d_VfxCreate> Create => new(new FhCallLocation("FFX.exe", 0x244DE0));
    private static FhCallHandle<d_VfxUpdate> Update => new(new FhCallLocation("FFX.exe", 0x2458A0));
    private static FhCallHandle<d_VfxLookup> Lookup => new(new FhCallLocation("FFX.exe", 0x29F620));

    // Bot: Resolved on first use: an FhCallHandle resolves its address and takes Fahrenheit's call-table lock each
    // time one is made, which costs more than these per-frame calls. A hook's next link is fixed once installed.
    private d_VfxCreate? _nextCreate;
    private d_VfxUpdate? _nextUpdate;
    private d_VfxLookup? _lookup;

    private readonly FhLogger _logger;
    private readonly BattleEffectTracker _battleEffects;
    private readonly Dictionary<nint, EffectOwner> _ownerByGeometry = new();
    private bool _changed;

    private FrozenDictionary<nint, EffectOwner> _published = FrozenDictionary<nint, EffectOwner>.Empty;

    public EffectOwnership(FhLogger logger, BattleEffectTracker battleEffects)
    {
        _logger        = logger;
        _battleEffects = battleEffects;
    }

    public static int LoadedMagicId => FhUtil.get_at<int>(LoadedMagicIdRva);

    // Bot: Objects created once and never updated (bsil05's waterfall sheets) are only seen at creation,
    // so creation is always tracked; per-frame updates only while some effect is suppressed.
    public bool TrackUpdates { get; set; }

    public void Install(FhModule owner)
    {
        if (!Create.hook(owner, h_create) || !Update.hook(owner, h_update))
            _logger.Error("[effects] VFX hooks failed; effects cannot be suppressed.");
    }

    public void PublishIfChanged()
    {
        if (!_changed) return;
        Volatile.Write(ref _published, _ownerByGeometry.ToFrozenDictionary());
        _changed = false;
    }

    // Bot: Render thread.
    public bool TryGetOwner(nint geometry, out EffectOwner owner)
        => Volatile.Read(ref _published).TryGetValue(geometry, out owner);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_create(uint keyLow, uint keyHigh, uint flags)
    {
        (_nextCreate ??= Create.chain_from(h_create).fnptr!)(keyLow, keyHigh, flags);
        Record(keyLow, keyHigh);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_update(uint keyLow, uint keyHigh)
    {
        (_nextUpdate ??= Update.chain_from(h_update).fnptr!)(keyLow, keyHigh);
        if (TrackUpdates) Record(keyLow, keyHigh);
    }

    private void Record(uint keyLow, uint keyHigh)
    {
        nint table = FhUtil.get_at<nint>(VfxTablePtrRva);
        if (table == 0) return;

        EffectOwner? owner = CurrentOwner();

        for (uint k = 0; k < MaxSubObjects; k++)
        {
            nint geometry = (_lookup ??= Lookup.fnptr!)(table, keyLow + k * SubObjectKeyStep, keyHigh);
            if (geometry == 0)
            {
                if (k > 0) break;
                continue;
            }
            Assign(geometry, owner);
        }
    }

    private EffectOwner? CurrentOwner()
    {
        if (FhUtil.get_at<byte>(InMagicCallRva) == 1) return new EffectOwner(EffectOwnerKind.Spell, LoadedMagicId);

        int entry = FhUtil.get_at<int>(FpCurrentEntryRva);
        if (entry >= 0) return new EffectOwner(EffectOwnerKind.FieldEntry, entry);

        return _battleEffects.TryGetRunningEffect(out BattleEffectKey key) ? new EffectOwner(EffectOwnerKind.BattleEffect, key.Packed) : null;
    }

    // Bot: VFX objects come from a recycled pool, so an unowned creator clears any earlier claim.
    private void Assign(nint geometry, EffectOwner? owner)
    {
        if (owner is not EffectOwner known)
        {
            _changed |= _ownerByGeometry.Remove(geometry);
            return;
        }
        if (_ownerByGeometry.TryGetValue(geometry, out EffectOwner current) && current == known) return;

        _ownerByGeometry[geometry] = known;
        _changed = true;
    }
}
