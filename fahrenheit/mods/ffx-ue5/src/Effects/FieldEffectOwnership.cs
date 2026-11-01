using System.Collections.Frozen;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Which field particle entry owns each Phyre VFX object. Game thread: pppFpLoop sets g_fpCurIndex
// while it runs an entry's program, and the program creates and updates its VFX objects through
// graphicVFXCreate/graphicVFXUpdate. The map is published immutably for the render thread.
internal sealed unsafe class FieldEffectOwnership
{
    private const nint FpCurrentEntryRva = 0x83A504; // g_fpCurIndex, -1 outside pppFpLoop
    private const nint InMagicCallRva    = 0xD3335C; // 1 while the loaded magic DLL runs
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

    private readonly FhLogger _logger;
    private readonly Dictionary<nint, int> _entryByGeometry = new();
    private bool _changed;

    private FrozenDictionary<nint, int> _published = FrozenDictionary<nint, int>.Empty;

    public FieldEffectOwnership(FhLogger logger)
    {
        _logger = logger;
    }

    // Bot: Objects created once and never updated (bsil05's waterfall sheets) are only seen at creation,
    // so creation is always tracked; per-frame updates only while some field effect is suppressed.
    public bool TrackUpdates { get; set; }

    public void Install(FhModule owner)
    {
        if (!Create.hook(owner, h_create) || !Update.hook(owner, h_update))
            _logger.Error("[field-effects] VFX hooks failed; field effects cannot be suppressed.");
    }

    public void PublishIfChanged()
    {
        if (!_changed) return;
        Volatile.Write(ref _published, _entryByGeometry.ToFrozenDictionary());
        _changed = false;
    }

    // Bot: Render thread.
    public bool TryGetEntry(nint geometry, out int entry)
        => Volatile.Read(ref _published).TryGetValue(geometry, out entry);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_create(uint keyLow, uint keyHigh, uint flags)
    {
        Create.chain_from(h_create).fnptr!(keyLow, keyHigh, flags);
        Record(keyLow, keyHigh);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_update(uint keyLow, uint keyHigh)
    {
        Update.chain_from(h_update).fnptr!(keyLow, keyHigh);
        if (TrackUpdates) Record(keyLow, keyHigh);
    }

    private void Record(uint keyLow, uint keyHigh)
    {
        nint table = FhUtil.get_at<nint>(VfxTablePtrRva);
        if (table == 0) return;

        int entry = FhUtil.get_at<byte>(InMagicCallRva) == 1 ? -1 : FhUtil.get_at<int>(FpCurrentEntryRva);

        for (uint k = 0; k < MaxSubObjects; k++)
        {
            nint geometry = Lookup.fnptr!(table, keyLow + k * SubObjectKeyStep, keyHigh);
            if (geometry == 0)
            {
                if (k > 0) break;
                continue;
            }
            Assign(geometry, entry);
        }
    }

    // Bot: VFX objects come from a recycled pool, so a non-field owner clears any field claim.
    private void Assign(nint geometry, int entry)
    {
        if (entry < 0)
        {
            _changed |= _entryByGeometry.Remove(geometry);
            return;
        }
        if (_entryByGeometry.TryGetValue(geometry, out int known) && known == entry) return;

        _entryByGeometry[geometry] = entry;
        _changed = true;
    }
}
