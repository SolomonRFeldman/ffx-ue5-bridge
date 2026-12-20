using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Text.Json;

using Fahrenheit;

namespace FfxUe5;

// Bot: Writes one room's script save variables (what its event scripts compare and store, across its event files)
// to GameHarnessLayout.RoomStateFile in the mod folder, for ffx-game-harness's room_state. Game thread (CdFiles).
internal sealed unsafe class RoomStateWriter(string modDir)
{
    private Dictionary<string, List<string>>? _eventFilesByRoom;

    public string Path => System.IO.Path.Join(modDir, GameHarnessLayout.RoomStateFile);

    public bool TryWrite(string room, FhLogger log)
    {
        _eventFilesByRoom ??= FieldEffectAttachmentReader.EventFilesByRoom(CdFileNames.All());
        if (!_eventFilesByRoom.TryGetValue(room, out List<string>? eventFiles))
        {
            log.Warning($"[game-harness] room state: no event files for room '{room}'");
            return false;
        }

        var merged = new SortedDictionary<int, ScriptSaveVariableUse>();
        foreach (string eventFile in eventFiles)
        {
            byte* file = CdFiles.Read(eventFile, out int length);
            if (file == null) continue;
            try
            {
                Dictionary<int, ScriptSaveVariableUse> uses = ScriptSaveVariableScanner.Scan(file, length)
                    ?? throw new InvalidOperationException($"{eventFile} is not an event script FFX's layout describes");
                foreach (ScriptSaveVariableUse use in uses.Values) Merge(merged, use);
            }
            finally
            {
                NativeMemory.AlignedFree(file);
            }
        }

        Write(room, eventFiles, merged.Values);
        return true;
    }

    private static void Merge(SortedDictionary<int, ScriptSaveVariableUse> merged, ScriptSaveVariableUse use)
    {
        if (!merged.TryGetValue(use.Offset, out ScriptSaveVariableUse? into))
        {
            merged[use.Offset] = use;
            return;
        }
        into.Elements = Math.Max(into.Elements, use.Elements);
        into.Compared.UnionWith(use.Compared);
        into.Stored.UnionWith(use.Stored);
    }

    private void Write(string room, List<string> eventFiles, IEnumerable<ScriptSaveVariableUse> uses)
    {
        Directory.CreateDirectory(System.IO.Path.GetDirectoryName(Path)!);
        using FileStream stream = File.Create(Path);
        using var json = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true });

        json.WriteStartObject();
        json.WriteString("room", room);
        json.WriteStartArray("event_files");
        foreach (string eventFile in eventFiles) json.WriteStringValue(eventFile[(eventFile.LastIndexOf('/') + 1)..]);
        json.WriteEndArray();
        json.WriteStartArray("variables");
        foreach (ScriptSaveVariableUse use in uses)
        {
            json.WriteStartObject();
            json.WriteString("offset", $"0x{use.Offset:X}");
            json.WriteString("type", use.Type.ToString().ToLowerInvariant());
            if (use.Elements > 1) json.WriteNumber("elements", use.Elements);
            WriteSet(json, "compared", use.Compared);
            WriteSet(json, "stored", use.Stored);
            json.WriteEndObject();
        }
        json.WriteEndArray();
        json.WriteEndObject();
    }

    private static void WriteSet(Utf8JsonWriter json, string name, SortedSet<string> values)
    {
        json.WriteStartArray(name);
        foreach (string value in values) json.WriteStringValue(value);
        json.WriteEndArray();
    }
}
