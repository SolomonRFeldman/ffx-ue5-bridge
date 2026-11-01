using System;
using System.Collections.Frozen;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: PoC probe for effect replacement. Game thread: attributes each Phyre VFX object to its owner
// (field particle entry, magic DLL, other), dumps the room's field particle table and logs the battle
// effect state machine. Render thread: scopes the owner of the dynamic-mesh segment being drawn
// (FUN_00498500 issues its DrawIndexed synchronously) and counts effect-shader draws per owner.
// Delete once the design is settled.
[FhLoad(FhGameId.FFX)]
public sealed unsafe class EffectOwnershipProbeModule : FhModule
{
    // Bot: Addresses from Ghidra (RVA = VA - 0x400000).
    private const nint FpActiveRva     = 0x8EC1F0; // g_fpActive, pppFpLoop runs nothing while 0
    private const nint FpCurIndexRva   = 0x83A504; // g_fpCurIndex, -1 outside pppFpLoop
    private const nint FpHeaderPtrRva  = 0x92C258; // -> header, +4 u16 entry count, +0x20 entries (0x50)
    private const nint FpPartRva       = 0x92C260; // FpPart[128], stride 0x80
    private const nint FpBindRva       = 0x930260; // FpBind[128], stride 0x4C
    private const nint InMagicCallRva  = 0xD3335C; // 1 around the loaded magic DLL's per-frame calls
    private const nint MagicIdRva      = 0x864CA0;
    private const nint ChrBasePtrRva   = 0xD334D4;
    private const nint GlobalSlotState = 0xD33364;
    private const int  ChrStride       = 0xF90;
    private const int  ChrCount        = 0x1F;

    // Bot: ET effect engine pass FUN_0080cc00(world, list) runs every unit of a world's update or draw list.
    // While it runs, DAT_012a12fc points at its context and ctx+0x220 at the unit being processed.
    // Unit +0x1A effNo<<8, +0x1E effect file slot, +0x18 anchor chr, +0x14 owner index.
    private const nint EtPassContextPtrRva = 0xEA12FC;
    private const int  EtCurrentUnitOffset = 0x220;
    private const int  EtCurrentIndexOffset = 0x214;
    private const int  EtUnitPoolCopyOffset = 0x320; // ctx+0x300 holds a copy of the world header
    private const int  EtUnitStride        = 0x100;
    // Bot: FUN_0080bd50(world) is a second per-unit pass (unit+0xBB picks the function); its context comes from
    // the scratch stack FUN_007e6a00: top = DAT_0119fe10[DAT_02332ea1], the same +0x214/+0x220 layout.
    private const nint EtWorldPtrsRva     = 0xEA40C0;
    private const nint ScratchTopsRva     = 0xD9FE10;
    private const nint ScratchDepthRva    = 0x1F32EA1;

    private const nint VfxTablePtrRva          = 0x8CCA6C; // ClassVFXRenderDataTable*
    private const nint DynamicMeshInstanceVtbl = 0x744128; // ClassDynamicMeshInstance; +0xC = owning geometry
    private const nint VfxGeometryVtbl         = 0x747E40; // VFXDynamicGeometry

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_VfxCreate(uint lo, uint hi, uint flags);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_VfxUpdate(uint lo, uint hi);
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate nint d_VfxLookup(nint table, uint lo, uint hi);
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_RenderSegment(nint self, nint ctx, nint dmi, nint segment, nint streams, nint indexBlock, uint flag);

    private static FhCallHandle<d_VfxCreate>     Create        => new(new FhCallLocation("FFX.exe", 0x244DE0));
    private static FhCallHandle<d_VfxUpdate>     Update        => new(new FhCallLocation("FFX.exe", 0x2458A0));
    private static FhCallHandle<d_VfxLookup>     Lookup        => new(new FhCallLocation("FFX.exe", 0x29F620));
    private static FhCallHandle<d_RenderSegment> RenderSegment => new(new FhCallLocation("FFX.exe", 0x098500));
    // Bot: FUN_007fd7f0(file, group, effNo, ownerKey) creates every world-0 root unit; the new root's pointer
    // is in DAT_012a12f8 afterwards. Children carry their parent's pool index at +0x1C (0 on a root).
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_EtSpawnRoot(nint file, int group, int effNo, int ownerKey);
    private static FhCallHandle<d_EtSpawnRoot>   EtSpawnRoot   => new(new FhCallLocation("FFX.exe", 0x3FD7F0));
    private const nint EtLastRootPtrRva     = 0xEA12F8;
    private const nint BattleCommonFileRva  = 0xD2A95C;
    private const nint SystemEtFileRva      = 0xD9FE98;
    private const nint ModelRegistryRva     = 0xEA22C0; // 240 x 0x20: +0x08 effect file, +0x0E chr id
    private const int  ModelRegistryCount   = 240;
    private const int  EtParentIndexOffset  = 0x1C;

    // Bot: Game thread only. Root unit pointer -> "source effNo key".
    private static readonly Dictionary<nint, string> _rootLabels = new();

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_EtUnitPass(ushort world);
    private static FhCallHandle<d_EtUnitPass>    EtUnitPass    => new(new FhCallLocation("FFX.exe", 0x40BD50));

    private static nint _unitPassContext;
    private static int  _unitPassWorld;

    // Bot: Game thread only.
    private readonly Dictionary<nint, string> _ownerByGeometry = new();
    private readonly Dictionary<string, HashSet<nint>> _geometryByOwnerWindow = new();
    private bool _ownersChanged;

    // Bot: Published to the render thread.
    private FrozenDictionary<nint, string> _publishedOwners = FrozenDictionary<nint, string>.Empty;

    [ThreadStatic] private static string? _drawOwner;
    [ThreadStatic] private static bool    _insideSegment;

    private readonly HashSet<nint> _effectPixelShaders = new();
    private readonly object _drawCountLock = new();
    private Dictionary<string, int> _effectDrawsByOwner = new();

    private readonly byte[] _chrStates = new byte[ChrCount];
    private byte _globalState;
    private string _level = "";
    private string _fpSignature = "";
    private int _tick;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        bool ok = Create.hook(this, h_create) & Update.hook(this, h_update) & RenderSegment.hook(this, h_render_segment)
                & EtUnitPass.hook(this, h_et_unit_pass) & EtSpawnRoot.hook(this, h_et_spawn_root);
        _logger.Info($"[effect-probe] hooks installed={ok}");
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        FhApi.Events.Common.Rendering.PixelShaderCreated.subscribe(on_pixel_shader_created);
        FhApi.Events.Common.Rendering.DrawIndexed.subscribe(on_draw_indexed);
        return true;
    }

    private static string CurrentOwner(uint keyHigh)
    {
        int fpIndex = FhUtil.get_at<int>(FpCurIndexRva);
        if (FhUtil.get_at<byte>(InMagicCallRva) == 1) return $"magic {FhUtil.get_at<int>(MagicIdRva):X4}";
        if (fpIndex >= 0) return $"fp {fpIndex}";
        string? etOwner = CurrentEtUnitOwner();
        if (etOwner != null) return etOwner;
        if (_unmatchedKeyHighs.Count < 16) _unmatchedKeyHighs.Add(keyHigh);
        return "other";
    }

    private static readonly HashSet<uint> _unmatchedKeyHighs = new();

    private static string? CurrentEtUnitOwner()
    {
        nint mainContext = FhUtil.get_at<nint>(EtPassContextPtrRva);
        if (mainContext != 0) return DescribeEtUnit("main", mainContext, *(nint*)(mainContext + EtUnitPoolCopyOffset));

        if (_unitPassContext != 0)
        {
            nint world = FhUtil.get_at<nint>(EtWorldPtrsRva + _unitPassWorld * 4);
            return DescribeEtUnit($"pass{_unitPassWorld}", _unitPassContext, world == 0 ? 0 : *(nint*)(world + 0x20));
        }
        return null;
    }

    private static string DescribeEtUnit(string pass, nint context, nint pool)
    {
        byte* unit = *(byte**)(context + EtCurrentUnitOffset);
        short index = *(short*)(context + EtCurrentIndexOffset);
        if (unit == null || pool == 0 || index < 0 || (nint)unit != pool + index * EtUnitStride) return $"et {pass} no-unit";

        byte* root = unit;
        for (int depth = 0; depth < 16; depth++)
        {
            ushort parent = *(ushort*)(root + EtParentIndexOffset);
            if (parent == 0) break;
            root = (byte*)(pool + parent * EtUnitStride);
        }

        string identity = _rootLabels.TryGetValue((nint)root, out string? label)
            ? label
            : $"unlabelled id={*(ushort*)(root + 0x1A):X4}";
        return $"et {identity} chr {unit[0x18]:X2}";
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_et_spawn_root(nint file, int group, int effNo, int ownerKey)
    {
        int result = EtSpawnRoot.chain_from(h_et_spawn_root).fnptr!(file, group, effNo, ownerKey);
        try
        {
            nint root = FhUtil.get_at<nint>(EtLastRootPtrRva);
            if (result != -1 && root != 0)
            {
                string label = $"{DescribeEffectFile(file)} eff {effNo:X2}{(group != 0 ? $" group {group}" : "")}";
                _rootLabels[root] = label;
                _logger.Info($"[effect-probe] tick {_tick} et spawn {label} key={ownerKey:X8} root={root:X8}");
            }
        }
        catch (Exception ex) { _logger.Error($"[effect-probe] et spawn: {ex.Message}"); }
        return result;
    }

    private static string DescribeEffectFile(nint file)
    {
        if (file == 0) return "file-null";
        if (file == FhUtil.get_at<nint>(BattleCommonFileRva)) return "battle-common";
        if (file == FhUtil.get_at<nint>(SystemEtFileRva)) return "system";
        byte* registry = FhUtil.ptr_at<byte>(ModelRegistryRva);
        for (int i = 0; i < ModelRegistryCount; i++)
        {
            byte* entry = registry + i * 0x20;
            if (*(nint*)(entry + 0x08) == file) return $"model#{i}(chr {*(ushort*)(entry + 0x0E):X2})";
        }
        return $"file-{file:X8}";
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_et_unit_pass(ushort world)
    {
        byte depth = FhUtil.get_at<byte>(ScratchDepthRva);
        _unitPassContext = FhUtil.get_at<nint>(ScratchTopsRva + depth * 4);
        _unitPassWorld = world;
        EtUnitPass.chain_from(h_et_unit_pass).fnptr!(world);
        _unitPassContext = 0;
    }


    private void Note(uint lo, uint hi)
    {
        nint table = FhUtil.get_at<nint>(VfxTablePtrRva);
        if (table == 0) return;

        string owner = CurrentOwner(hi);

        // Bot: graphicVFXUpdate walks sub-objects keyed lo + k * 10000; map every live one.
        for (uint k = 0; k < 32; k++)
        {
            nint geometry = Lookup.fnptr!(table, lo + k * 10000, hi);
            if (geometry == 0) { if (k > 0) break; continue; }

            if (!_ownerByGeometry.TryGetValue(geometry, out string? known) || known != owner)
            {
                _ownerByGeometry[geometry] = owner;
                _ownersChanged = true;
            }
            if (!_geometryByOwnerWindow.TryGetValue(owner, out HashSet<nint>? set)) _geometryByOwnerWindow[owner] = set = new();
            set.Add(geometry);
        }
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_create(uint lo, uint hi, uint flags)
    {
        Create.chain_from(h_create).fnptr!(lo, hi, flags);
        try { Note(lo, hi); } catch (Exception ex) { _logger.Error($"[effect-probe] create: {ex.Message}"); }
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_update(uint lo, uint hi)
    {
        Update.chain_from(h_update).fnptr!(lo, hi);
        try { Note(lo, hi); } catch (Exception ex) { _logger.Error($"[effect-probe] update: {ex.Message}"); }
    }

    // Bot: Render thread. The segment's DrawIndexed happens inside the original call.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvThiscall) ])]
    private void h_render_segment(nint self, nint ctx, nint dmi, nint segment, nint streams, nint indexBlock, uint flag)
    {
        _drawOwner = ResolveDrawOwner(dmi);
        _insideSegment = true;
        RenderSegment.chain_from(h_render_segment).fnptr!(self, ctx, dmi, segment, streams, indexBlock, flag);
        _insideSegment = false;
        _drawOwner = null;
    }

    private string ResolveDrawOwner(nint dmi)
    {
        nint baseAddr = (nint)FhUtil.ptr_at<byte>(0);
        if (dmi == 0 || *(nint*)dmi != baseAddr + DynamicMeshInstanceVtbl) return "segment:non-vfx-instance";

        nint geometry = *(nint*)(dmi + 0xC);
        if (geometry == 0) return "segment:null-geometry";
        if (*(nint*)geometry != baseAddr + VfxGeometryVtbl) return $"segment:geometry-vtbl-{*(nint*)geometry - baseAddr + 0x400000:X}";

        return Volatile.Read(ref _publishedOwners).TryGetValue(geometry, out string? owner) ? owner : "segment:unmapped-vfx";
    }

    private void on_pixel_shader_created(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;
        if (FfxEffectShaderTable.TryResolvePixel(FfxShaderHash.Of(e.Bytecode), out _, out _))
            lock (_effectPixelShaders) _effectPixelShaders.Add(e.PixelShader);
    }

    // Bot: Render thread. Counts draws with an effect pixel shader by the owner scoped above.
    private void on_draw_indexed(UiDrawIndexedEventArgs e)
    {
        bool effectShader;
        lock (_effectPixelShaders) effectShader = _effectPixelShaders.Contains(e.BoundPixelShader);
        if (!effectShader) return;

        string owner = _insideSegment ? _drawOwner ?? "segment:null" : "outside-segment";
        lock (_drawCountLock)
        {
            _effectDrawsByOwner.TryGetValue(owner, out int count);
            _effectDrawsByOwner[owner] = count + 1;
        }
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        try
        {
            _tick++;
            if (_ownersChanged)
            {
                Volatile.Write(ref _publishedOwners, _ownerByGeometry.ToFrozenDictionary());
                _ownersChanged = false;
            }
            PollLevelAndFpTable();
            PollBattleEffects();
            if (_tick % 150 == 0) LogOwnerSummary();
        }
        catch (Exception ex)
        {
            _logger.Error($"[effect-probe] poll: {ex.Message}");
        }
    }

    private void PollLevelAndFpTable()
    {
        string level = SceneIdentitySource.ReadLevelName() ?? "";
        nint header = FhUtil.get_at<int>(FpActiveRva) == 0 ? 0 : FhUtil.get_at<nint>(FpHeaderPtrRva);
        int count = header == 0 ? 0 : *(ushort*)(header + 4);

        var sb = new StringBuilder();
        var signature = new StringBuilder(level).Append('|').Append(count);
        for (int i = 0; i < count; i++)
        {
            byte* entry = (byte*)header + 0x20 + i * 0x50;
            byte* part  = (byte*)FhUtil.ptr_at<byte>(FpPartRva) + i * 0x80;
            byte* bind  = (byte*)FhUtil.ptr_at<byte>(FpBindRva) + i * 0x4C;

            int    state   = *(int*)part;
            string stat    = state == -0x1000 ? "STOP" : state >= 0 ? $"WAIT{state}" : (part[0x1D] != 0 ? "END" : "RUN");
            uint   flags   = *(uint*)bind;
            bool   shown   = (flags & 0x10) == 0;
            ushort id      = *(ushort*)(entry + 0x44);
            ushort group   = *(ushort*)(entry + 0x46);
            var    pos     = *(Vector4*)(part + 0x40);
            var    rot     = *(Vector4*)(part + 0x50);
            var    scale   = *(Vector4*)(part + 0x60);
            int    program = *(int*)(entry + 0x34);

            string coarse = stat.StartsWith("WAIT") ? "WAIT" : stat;
            signature.Append($"|{coarse}{(shown ? "" : "h")}{flags & 0xF}");
            sb.Append($"\n  fp {i,3} id={id,5} G={group,3} prog={program,3} {stat,-8} {(shown ? "shown " : "HIDDEN")} bind={flags & 0xF}:{*(int*)(bind + 4)}/{*(int*)(bind + 8)} " +
                      $"pos=({pos.X:F1},{pos.Y:F1},{pos.Z:F1}) rot=({rot.X:F2},{rot.Y:F2},{rot.Z:F2}) scale=({scale.X:F2},{scale.Y:F2},{scale.Z:F2})");
        }

        string sig = signature.ToString();
        if (sig == _fpSignature) return;
        _fpSignature = sig;
        _level = level;
        _logger.Info($"[effect-probe] tick {_tick} level={level} fp entries={count}{sb}");
    }

    private void PollBattleEffects()
    {
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0) return;
        nint chrBase = FhUtil.get_at<nint>(ChrBasePtrRva);
        if (chrBase == 0) return;

        for (int chr = 0; chr < ChrCount; chr++)
        {
            byte* c = (byte*)chrBase + chr * ChrStride;
            byte state = c[0xDFB];
            if (state == _chrStates[chr]) continue;

            var targets = new List<string>();
            for (int t = 0; t < 31 && c[0xD40 + t] != 0xFF; t++) targets.Add($"{c[0xD40 + t]:X2}");

            _logger.Info($"[effect-probe] tick {_tick} chr {chr:X2} effect state {_chrStates[chr]}->{state} " +
                         $"magic={FhUtil.get_at<int>(MagicIdRva):X4} counter={*(int*)(c + 0xE1C)} " +
                         $"targetMask={*(uint*)(c + 0xDC0):X8} targets=[{string.Join(',', targets)}]");
            _chrStates[chr] = state;
        }

        byte global = FhUtil.get_at<byte>(GlobalSlotState);
        if (global != _globalState)
        {
            _logger.Info($"[effect-probe] tick {_tick} global effect state {_globalState}->{global} magic={FhUtil.get_at<int>(MagicIdRva):X4}");
            _globalState = global;
        }
    }

    private void LogOwnerSummary()
    {
        Dictionary<string, int> draws;
        lock (_drawCountLock)
        {
            draws = _effectDrawsByOwner;
            _effectDrawsByOwner = new();
        }

        string objects = string.Join(", ", _geometryByOwnerWindow.OrderBy(kv => kv.Key).Select(kv => $"{kv.Key}:{kv.Value.Count}"));
        string drawText = string.Join(", ", draws.OrderBy(kv => kv.Key).Select(kv => $"{kv.Key}:{kv.Value}"));
        string unmatched = string.Join(",", _unmatchedKeyHighs.Select(h => h.ToString("X8")));
        _logger.Info($"[effect-probe] tick {_tick} level={_level} mapped={_ownerByGeometry.Count}\n  vfx objects: {objects}\n  effect-shader draws: {drawText}\n  other key-hi samples: {unmatched}");
        _geometryByOwnerWindow.Clear();
        _unmatchedKeyHighs.Clear();
    }
}
