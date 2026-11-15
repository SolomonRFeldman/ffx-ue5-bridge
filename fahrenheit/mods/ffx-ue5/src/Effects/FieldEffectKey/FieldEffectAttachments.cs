using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: A room's event script attaches the fp entries with FpId to a joint of the model ModelId.
internal readonly record struct FieldEffectAttachment(short FpId, int ModelId);

// Bot: Reads which models a room's event scripts attach its fp entries to. A worker loads its model (atel call 0x0001
// or 0x0134, the model id last) and attaches fp ids to its joints (0x8009 [fp id, joint]). FFX attaches the first
// entry whose id (entry +0x44) matches (FUN_0072a530). Calls whose arguments the script computes are not read.
internal static unsafe partial class FieldEffectAttachmentReader
{
    private const ushort CallLoadModel      = 0x0001;
    private const ushort CallLoadModelAlt   = 0x0134;
    private const ushort CallAttachToJoint  = 0x8009;
    private const int    EventChunkSlot     = 4;
    private const int    WorkerOffsetTable  = 0x38;

    [GeneratedRegex(@"^host0:/ffx/master/jppc/event/obj/[^/]+/([a-z]{4}\d{2})\d{2}/\1\d{2}\.ebp$", RegexOptions.IgnoreCase)]
    private static partial Regex EventFile();

    // Bot: Every room's event files (bsil05 -> bsil0500.ebp; bsvr00 has bsvr0000, 0001 and 0002), by room folder.
    public static Dictionary<string, List<string>> EventFilesByRoom(IEnumerable<string> cdFileNames)
    {
        var byRoom = new Dictionary<string, List<string>>(StringComparer.OrdinalIgnoreCase);
        foreach (string name in cdFileNames)
        {
            Match match = EventFile().Match(name);
            if (!match.Success) continue;
            if (!byRoom.TryGetValue(match.Groups[1].Value, out List<string>? files)) byRoom[match.Groups[1].Value] = files = [];
            files.Add(name);
        }
        return byRoom;
    }

    // Bot: Null when the room has no such event file. Game thread (CdFiles).
    public static List<FieldEffectAttachment>? Read(string eventFile)
    {
        byte* file = CdFiles.Read(eventFile, out int length);
        if (file == null) return null;
        try
        {
            return Read(file, length) ?? throw new InvalidOperationException($"{eventFile} is not an event script FFX's layout describes");
        }
        finally
        {
            NativeMemory.AlignedFree(file);
        }
    }

    private static List<FieldEffectAttachment>? Read(byte* file, int length)
    {
        if (length < EventChunkSlot + sizeof(int) || !new ReadOnlySpan<byte>(file, 4).SequenceEqual("EV01"u8)) return null;
        int chunkOffset = *(int*)(file + EventChunkSlot);

        List<AtelCallSite>? calls = AtelCallDecoder.Calls(file, length, chunkOffset);
        long[]? entryPoints = calls == null ? null : WorkerEntryPoints(file, length, chunkOffset);
        if (calls == null || entryPoints == null) return null;

        var modelsByWorker = new Dictionary<int, HashSet<int>>();
        var fpIdsByWorker = new Dictionary<int, HashSet<short>>();
        foreach (AtelCallSite call in calls)
        {
            int worker = WorkerAt(entryPoints, call.Position);
            if (call.CallId is CallLoadModel or CallLoadModelAlt && call.LastArgs(1)[0] is int model)
                AddTo(modelsByWorker, worker, model);
            else if (call.CallId == CallAttachToJoint && call.LastArgs(2)[0] is int fpId)
                AddTo(fpIdsByWorker, worker, (short)fpId);
        }

        return fpIdsByWorker
            .Where(worker => modelsByWorker.ContainsKey(worker.Key))
            .SelectMany(worker => worker.Value.SelectMany(fpId => modelsByWorker[worker.Key].Select(model => new FieldEffectAttachment(fpId, model))))
            .ToList();
    }

    // Bot: Every worker's code-relative entry points, each packed as (entry point << 16 | worker), sorted. Worker
    // headers sit at chunk-relative u32 offsets from chunk +0x38 (noclip.website's FFX script reader, MIT).
    private static long[]? WorkerEntryPoints(byte* file, int length, int chunkOffset)
    {
        AtelScriptChunk* chunk = (AtelScriptChunk*)(file + chunkOffset);
        var points = new List<long>();
        for (int worker = 0; worker < chunk->script_num; worker++)
        {
            long slot = chunkOffset + WorkerOffsetTable + 4L * worker;
            if (slot + 4 > length) return null;
            long header = chunkOffset + (long)*(uint*)(file + slot);
            if (header + sizeof(AtelScriptHeader) > length) return null;

            AtelScriptHeader* script = (AtelScriptHeader*)(file + header);
            long table = chunkOffset + (long)script->offset_entry_points_table;
            if (table + 4L * script->entry_point_count > length) return null;
            for (int entry = 0; entry < script->entry_point_count; entry++) points.Add((long)*(uint*)(file + table + 4L * entry) << 16 | (uint)worker);
        }
        points.Sort();
        return points.ToArray();
    }

    // Bot: The worker whose nearest entry point at or before position starts the code there.
    private static int WorkerAt(long[] entryPoints, long position)
    {
        int worker = -1;
        foreach (long point in entryPoints)
        {
            if (point >> 16 > position) break;
            worker = (int)(point & 0xFFFF);
        }
        return worker;
    }

    private static void AddTo<T>(Dictionary<int, HashSet<T>> sets, int worker, T value)
    {
        if (!sets.TryGetValue(worker, out HashSet<T>? set)) sets[worker] = set = [];
        set.Add(value);
    }
}
