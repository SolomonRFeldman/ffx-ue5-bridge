using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;

using Fahrenheit;
using Fahrenheit.Events;
using Fahrenheit.FFX;
using FFXFhCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

[FhLoad(FhGameId.FFX)]
public sealed unsafe class UiStateLogModule : FhModule
{
    // === Shared MMF layout v2 ===
    // 0-15:     camera/scene data (written by DataSyncModule)
    // 16-23:    UI_FrameCounter (u64)
    // 24-31:    UI_ElementCount (u32)
    // 32-39:    UI_Generation (u64) — even=stable, odd=writer in progress
    // 40-63:    reserved
    // 64-127:   reserved (string table — future use)
    // 128-255:  reserved
    // 256+:     UI element array (each 64 bytes)
    public const int    MMF_SIZE         = 256 + 4096 * 64;
    public const string MMF_NAME         = "FFX_UE5_Data";
    public const int    HEADER_BYTES     = 256;
    public const int    ELEMENT_BYTES    = 64;
    public const int    ELEMENT_CAPACITY = (MMF_SIZE - HEADER_BYTES) / ELEMENT_BYTES;

    public const int OFF_UI_FRAME      = 16;
    public const int OFF_UI_ELEM_COUNT = 24;
    public const int OFF_UI_GEN        = 32;

    // Element kinds (byte 0)
    public const byte EK_SHAPE = 0;
    public const byte EK_FONT  = 1;

    private MemoryMappedFile?         _mmf;
    private MemoryMappedViewAccessor? _accessor;

    private ulong _frameCounter;
    private ulong _generation;
    private readonly byte[] _entryBuf = new byte[ELEMENT_BYTES];

    // Lifetime counters
    private ulong _cntShape;
    private ulong _cntFont;
    private ulong _cntFnDraw;
    private ulong _cntTexNameHook;
    private readonly Stopwatch _uptime = new();
    private double _lastLogSec;

    // Per-frame element list
    private readonly object           _frameLock      = new();
    private readonly List<ElementRec> _frameElements  = new(capacity: 256);
    private readonly HashSet<long>    _frameSigSeen   = new(capacity: 256);

    // TkMenu.fn_draw dynamic hooking
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_TkMenuFnDraw(TkMenu* menu);

    private readonly Dictionary<nint, d_TkMenuFnDraw> _fnDrawDelegates = new();
    private readonly Dictionary<nint, string>         _fnDrawNames     = new();
    private nint _lastActiveFnDraw;

    // fn_draw retry schedule (menus are lazily allocated)
    private readonly HashSet<int> _fnDrawRetrySchedule = [1, 2, 4, 8, 16, 32];

    private struct ElementRec
    {
        public byte  Kind;
        public uint  Arg0;
        public uint  Arg1;
        public float A0, A1, A2, A3, A4, A5;
        public ulong T0, T1, T2;
    }

    private const int FONT_TEXT_BYTES = 24;

    // --- Module init ---

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _logger.Info("UiStateLogModule::init — minimal UI state logger");

        try
        {
            _mmf = MemoryMappedFile.CreateOrOpen(MMF_NAME, MMF_SIZE);
            _accessor = _mmf.CreateViewAccessor(0, MMF_SIZE, MemoryMappedFileAccess.Write);
            _accessor.Write(OFF_UI_FRAME,      0UL);
            _accessor.Write(OFF_UI_ELEM_COUNT, 0u);
            _accessor.Write(OFF_UI_GEN,        0UL);
            _logger.Info($"  MMF ready: capacity={ELEMENT_CAPACITY} ({MMF_SIZE - HEADER_BYTES} bytes)");
        }
        catch (Exception ex)
        {
            _logger.Warning($"  Failed to open MMF: {ex.Message}");
            return true;
        }

        InstallHooks();
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void InstallHooks()
    {
        if (FFXFhCall.TOMkpShapeXYWHUV.hook(this, h_TOMkpShapeXYWHUV))
            _logger.Info("  hooked TOMkpShapeXYWHUV");
        else
            _logger.Warning("  failed to hook TOMkpShapeXYWHUV");

        if (FFXFhCall.TOMkpCrossExtMesFontLClut.hook(this, h_TOMkpCrossExtMesFontLClut))
            _logger.Info("  hooked TOMkpCrossExtMesFontLClut");
        else
            _logger.Warning("  failed to hook TOMkpCrossExtMesFontLClut");

        if (FFXFhCall.TOGetShapTextureName.hook(this, h_TOGetShapTextureName))
            _logger.Info("  hooked TOGetShapTextureName");
        else
            _logger.Warning("  failed to hook TOGetShapTextureName");
    }

    // --- TkMenu.fn_draw dynamic hooking ---

    private static readonly (string name, nint globalAddr)[] TkMenuGlobals =
    [
        ("TkMenuBtlEnd",      0x859524),
        ("TkMenuSave",        0x859FF0),
        ("TkMenuLoad",        0x85A014),
        ("TkMenuHelp",        0x85A08C),
        ("TkMenuName",        0x85A0B0),
        ("TkMenuItem",        0x85A2FC),
        ("TkMenuAbility",     0x85A320),
        ("TkMenuConfig",      0x85A5E4),
        ("TkMenuSummon",      0x85A720),
        ("TkMenuEquip",       0x85A744),
        ("TkMenuLimit",       0x85A768),
        ("TkMenuStatus",      0x85A7D8),
        ("TkMenuKaizou",      0x85A7FC),
        ("TkMenuWShop",       0x85A844),
        ("TkMenuTuto",        0x85A8D8),
        ("TkMenuMain",        0x85B2B0),
        ("TkMenuAbilityMap2", 0x85B2F4),
        ("TkMenuHdd",         0x85B318),
        ("TkMenuWorldMap",    0x85B33C),
    ];

    private void DiscoverAndHookFnDraws()
    {
        _logger.Info("[fndraw] discovering TkMenu.fn_draw targets...");
        int hooked = 0, skipped = 0, notReady = 0;

        const nint FFX_CODE_LO = 0x00400000;
        const nint FFX_CODE_HI = 0x00C00000;

        foreach (var (name, globalAddr) in TkMenuGlobals)
        {
            if (_fnDrawNames.ContainsValue(name)) { hooked++; continue; }

            TkMenu* menu = FhUtil.ptr_at<TkMenu>(globalAddr);
            nint fnDrawAddr = (nint)menu->fn_draw;
            if (fnDrawAddr == 0) { notReady++; continue; }

            if (fnDrawAddr < FFX_CODE_LO || fnDrawAddr >= FFX_CODE_HI)
            {
                if (notReady + skipped <= 3)
                    _logger.Info($"  [fndraw] {name} fn_draw=0x{fnDrawAddr:X8} out of range, skipping");
                skipped++;
                continue;
            }

            _fnDrawNames[fnDrawAddr] = name;

            string capturedName = name;
            nint capturedAddr = fnDrawAddr;
            d_TkMenuFnDraw hookDel = (TkMenu* m) => h_TkMenuFnDraw(m, capturedName, capturedAddr);
            _fnDrawDelegates[fnDrawAddr] = hookDel;

            var handle = new FhMethodHandle<d_TkMenuFnDraw>(new FhMethodLocation(fnDrawAddr));
            if (handle.hook(this, hookDel))
            {
                hooked++;
                _logger.Info($"  [fndraw] hooked {name} fn_draw=0x{fnDrawAddr:X8}");
            }
            else
            {
                _logger.Warning($"  [fndraw] FAILED to hook {name} fn_draw=0x{fnDrawAddr:X8}");
                _fnDrawDelegates.Remove(fnDrawAddr);
                _fnDrawNames.Remove(fnDrawAddr);
            }
        }

        _logger.Info($"[fndraw] done: {hooked} hooked, {skipped} bad, {notReady} not-ready");
    }

    private unsafe void h_TkMenuFnDraw(TkMenu* menu, string name, nint fnDrawAddr)
    {
        try
        {
            _cntFnDraw++;
            nint prev = _lastActiveFnDraw;
            _lastActiveFnDraw = fnDrawAddr;

            if (_cntFnDraw <= 10 || prev != fnDrawAddr)
            {
                string prevName = prev != 0 && _fnDrawNames.TryGetValue(prev, out string? pn) ? pn : $"0x{prev:X8}";
                _logger.Info($"[fndraw] #{_cntFnDraw} {name} menu=0x{(nint)menu:X8} prev={prevName}");
            }
        }
        catch (Exception ex)
        {
            if (_cntFnDraw == 1) _logger.Warning($"[hook-err] TkMenu.fn_draw: {ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            if (_fnDrawDelegates.TryGetValue(fnDrawAddr, out var hookDel))
            {
                new FhMethodHandle<d_TkMenuFnDraw>(new FhMethodLocation(fnDrawAddr))
                    .chain_from(hookDel).fnptr!(menu);
            }
        }
    }

    // --- Hook bodies ---

    private void h_TOMkpShapeXYWHUV(int arg1, float x, float y, float w, float h,
                                    float uv_x1, float uv_y1, float uv_x2, float uv_y2)
    {
        try
        {
            _cntShape++;
            AddElement(new ElementRec
            {
                Kind = EK_SHAPE,
                Arg0 = (uint)arg1,
                A0   = x, A1 = y, A2 = w, A3 = h,
                A4   = uv_x1, A5 = uv_y1,
            });
        }
        catch (Exception ex)
        {
            if (_cntShape <= 5) _logger.Warning($"[hook-err] TOMkpShapeXYWHUV: {ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            FFXFhCall.TOMkpShapeXYWHUV.chain_from(h_TOMkpShapeXYWHUV).fnptr!(arg1, x, y, w, h, uv_x1, uv_y1, uv_x2, uv_y2);
        }
    }

    private unsafe void h_TOMkpCrossExtMesFontLClut(int arg1, byte* text, float x, float y,
                                                     byte color, float scale, float p7_unused)
    {
        try
        {
            _cntFont++;
            AddElement(new ElementRec
            {
                Kind = EK_FONT,
                Arg0 = (uint)arg1,
                Arg1 = color,
                A0   = x, A1 = y, A2 = scale,
                T0   = ReadTextBytes(text, 0),
                T1   = ReadTextBytes(text, 8),
                T2   = ReadTextBytes(text, 16),
            });
        }
        catch (Exception ex)
        {
            if (_cntFont == 1) _logger.Warning($"[hook-err] TOMkpCrossExtMesFontLClut: {ex.GetType().Name}: {ex.Message}");
        }
        finally
        {
            FFXFhCall.TOMkpCrossExtMesFontLClut.chain_from(h_TOMkpCrossExtMesFontLClut).fnptr!(arg1, text, x, y, color, scale, p7_unused);
        }
    }

    private unsafe byte* h_TOGetShapTextureName(int type_id)
    {
        try
        {
            _cntTexNameHook++;
            byte* ret = FFXFhCall.TOGetShapTextureName.chain_from(h_TOGetShapTextureName).fnptr!(type_id);

            if (_cntTexNameHook <= 40 || (_cntTexNameHook & 0xFF) == 0)
            {
                string path = "";
                if (ret != null)
                {
                    int len = 0;
                    while (len < 512 && ret[len] != 0) len++;
                    if (len > 0 && len < 512) path = Encoding.UTF8.GetString(ret, len);
                }
                _logger.Info($"[texname] #{_cntTexNameHook} typeId=0x{type_id:X4} path={path}");
            }

            return ret;
        }
        catch (Exception ex)
        {
            if (_cntTexNameHook <= 5) _logger.Warning($"[hook-err] TOGetShapTextureName: {ex.GetType().Name}: {ex.Message}");
            return null;
        }
    }

    // --- Element accumulation ---

    private void AddElement(ElementRec rec)
    {
        long sig = ElementSignature(rec);
        lock (_frameLock)
        {
            if (!_frameSigSeen.Add(sig)) return;
            _frameElements.Add(rec);
        }
    }

    private static long ElementSignature(ElementRec e)
    {
        unchecked
        {
            ulong h = 14695981039346656037UL;
            h = (h ^ e.Kind)       * 1099511628211UL;
            h = (h ^ e.Arg0)       * 1099511628211UL;
            h = (h ^ e.Arg1)       * 1099511628211UL;
            h = (h ^ (ulong)BitConverter.SingleToUInt32Bits(e.A0)) * 1099511628211UL;
            h = (h ^ (ulong)BitConverter.SingleToUInt32Bits(e.A1)) * 1099511628211UL;
            h = (h ^ (ulong)BitConverter.SingleToUInt32Bits(e.A2)) * 1099511628211UL;
            h = (h ^ (ulong)BitConverter.SingleToUInt32Bits(e.A3)) * 1099511628211UL;
            h = (h ^ (ulong)BitConverter.SingleToUInt32Bits(e.A4)) * 1099511628211UL;
            h = (h ^ (ulong)BitConverter.SingleToUInt32Bits(e.A5)) * 1099511628211UL;
            h = (h ^ e.T0)         * 1099511628211UL;
            h = (h ^ e.T1)         * 1099511628211UL;
            h = (h ^ e.T2)         * 1099511628211UL;
            return (long)h;
        }
    }

    // --- Serialization helpers ---

    private static ulong ReadTextBytes(byte* text, int offset)
    {
        if (text == null) return 0;
        return text[offset]
             | ((ulong)text[offset + 1] << 8)
             | ((ulong)text[offset + 2] << 16)
             | ((ulong)text[offset + 3] << 24)
             | ((ulong)text[offset + 4] << 32)
             | ((ulong)text[offset + 5] << 40)
             | ((ulong)text[offset + 6] << 48)
             | ((ulong)text[offset + 7] << 56);
    }

    private static void WriteU32(byte[] buf, int off, uint v)
    {
        buf[off]     = (byte)(v);
        buf[off + 1] = (byte)(v >> 8);
        buf[off + 2] = (byte)(v >> 16);
        buf[off + 3] = (byte)(v >> 24);
    }

    private static void WriteU64(byte[] buf, int off, ulong v)
    {
        for (int i = 0; i < 8; i++)
            buf[off + i] = (byte)(v >> (i * 8));
    }

    private static void WriteF32(byte[] buf, int off, float v)
    {
        WriteU32(buf, off, BitConverter.SingleToUInt32Bits(v));
    }

    private void WriteElement(long mmOffset, ElementRec e)
    {
        var b = _entryBuf;
        b[0] = e.Kind; b[1] = 0; b[2] = 0; b[3] = 0;
        WriteU32(b, 4,  e.Arg0);
        WriteU32(b, 8,  e.Arg1);
        WriteF32(b, 12, e.A0);
        WriteF32(b, 16, e.A1);
        WriteF32(b, 20, e.A2);
        WriteF32(b, 24, e.A3);
        WriteF32(b, 28, e.A4);
        WriteF32(b, 32, e.A5);
        WriteU64(b, 36, e.T0);
        WriteU64(b, 44, e.T1);
        WriteU64(b, 52, e.T2);
        _accessor!.WriteArray(mmOffset, b, 0, ELEMENT_BYTES);
    }

    // --- Text decoding ---

    private static string DecodeTextRaw(byte[] raw)
    {
        int len = 0;
        while (len < raw.Length && raw[len] != 0) len++;
        if (len == 0) return "";
        ReadOnlySpan<byte> src = new ReadOnlySpan<byte>(raw, 0, len + 1);
        Span<byte> dest = stackalloc byte[Math.Min(len * 4 + 4, 256)];
        int written = FhEncoding.decode(src, dest, flags: FhEncodingFlags.IMPLICIT_END);
        return written <= 0 ? "" : Encoding.UTF8.GetString(dest.Slice(0, written));
    }

    // --- FNV-1a hash (for future atlas T0 wiring) ---

    internal static ulong FnvHash(string s)
    {
        unchecked
        {
            ulong h = 14695981039346656037UL;
            for (int i = 0; i < s.Length; i++)
            {
                h ^= s[i];
                h *= 1099511628211UL;
            }
            return h;
        }
    }

    // --- Snapshot: write to MMF + log ---

    private void CommitSnapshot(ElementRec[] frameSnapshot)
    {
        _generation++;
        if ((_generation & 1) == 0) _generation++;
        _accessor!.Write(OFF_UI_GEN, _generation);

        _frameCounter++;
        _accessor.Write(OFF_UI_FRAME, _frameCounter);
        int n = Math.Min(frameSnapshot.Length, ELEMENT_CAPACITY);
        _accessor.Write(OFF_UI_ELEM_COUNT, (uint)n);

        for (int i = 0; i < n; i++)
            WriteElement(i * ELEMENT_BYTES + HEADER_BYTES, frameSnapshot[i]);

        _generation++;
        _accessor.Write(OFF_UI_GEN, _generation);
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        if (FhGlobal.game_id != FhGameId.FFX) return;
        if (_accessor == null) return;

        if (!_uptime.IsRunning) _uptime.Start();
        double sec = _uptime.Elapsed.TotalSeconds;

        // Retry fn_draw hooking at intervals (menus are lazily allocated)
        if (_fnDrawRetrySchedule.Remove((int)sec))
            DiscoverAndHookFnDraws();

        // Snapshot per-frame list
        ElementRec[] frameSnapshot;
        lock (_frameLock)
        {
            frameSnapshot = _frameElements.ToArray();
            _frameElements.Clear();
            _frameSigSeen.Clear();
        }

        CommitSnapshot(frameSnapshot);

        // Log every 60 frames (~2s at 30fps)
        if (sec - _lastLogSec >= 2.0 && sec > 1.0)
        {
            int shapes = 0, fonts = 0;
            foreach (var el in frameSnapshot)
            {
                if (el.Kind == EK_SHAPE) shapes++;
                else if (el.Kind == EK_FONT) fonts++;
            }

            _logger.Info($"[ui-snap] frame={_frameCounter} shape={shapes} font={fonts} " +
                         $"lifetime=[shape:{_cntShape} font:{_cntFont} fn_draw:{_cntFnDraw} texname:{_cntTexNameHook}]");

            // Active menu
            if (_lastActiveFnDraw != 0 && _fnDrawNames.TryGetValue(_lastActiveFnDraw, out string? menuName))
                _logger.Info($"[ui-snap]   active menu: {menuName}");

            // Sample decoded texts (up to 4)
            int fontLogged = 0;
            foreach (var el in frameSnapshot)
            {
                if (el.Kind != EK_FONT || fontLogged >= 4) continue;
                byte[] raw = new byte[FONT_TEXT_BYTES];
                BitConverter.GetBytes(el.T0).CopyTo(raw, 0);
                BitConverter.GetBytes(el.T1).CopyTo(raw, 8);
                BitConverter.GetBytes(el.T2).CopyTo(raw, 16);
                string decoded = DecodeTextRaw(raw);
                if (!string.IsNullOrEmpty(decoded))
                {
                    _logger.Info($"[ui-snap]   text: \"{decoded.Replace("\n", "\\n")}\" x={el.A0:F0} y={el.A1:F0} scale={el.A2:F2} color={el.Arg1}");
                    fontLogged++;
                }
            }

            // Log unique arg1 values from shapes
            var seenArg1 = new Dictionary<int, int>();
            foreach (var el in frameSnapshot)
            {
                if (el.Kind != EK_SHAPE) continue;
                int a1 = (int)el.Arg0;
                seenArg1.TryGetValue(a1, out int ac);
                seenArg1[a1] = ac + 1;
            }
            if (seenArg1.Count > 0)
            {
                _logger.Info($"[ui-snap]   unique arg1 values: {seenArg1.Count}");
                foreach (var (a, cnt) in seenArg1.OrderByDescending(x => x.Value).Take(5))
                    _logger.Info($"[ui-snap]     arg1={a} count={cnt}");
            }

            _lastLogSec = sec;
        }
    }
}
