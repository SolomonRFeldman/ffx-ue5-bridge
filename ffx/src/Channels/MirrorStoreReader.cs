using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Text;

namespace FfxUe5;

// Bot: Reads the keyed payloads of the plugin's FFXMirrorStoreWriter.h: a directory, replaced whole on every change, names
// each key's payload section. A payload is mapped only while it is copied, as FFX is short of address space.
internal sealed class MirrorStoreReader(string name)
{
    private const int OffEntryCount = 0;
    private const int OffEntries    = 16;

    private const int EntryPayloadId = 0;
    private const int EntryLength    = 4;
    private const int EntryKeyLength = 8;
    private const int EntryKey       = 12;

    private readonly record struct Payload(uint Id, int Length);

    private readonly GenerationalSectionReader _directory = new(name);
    private readonly HashSet<string> _changed = [];
    private Dictionary<string, Payload> _payloads = [];
    private bool _isListed;

    public IReadOnlyCollection<string> Keys => _payloads.Keys;

    // Bot: Re-reads the directory if it was replaced. A published one is never written again, so it reads without a seqlock.
    public void Refresh()
    {
        if (!_directory.Refresh(out bool replaced)) return;
        if (replaced) _isListed = false;
        if (_isListed) return;

        Relist(_directory.Current!);
        _isListed = true;
    }

    // Bot: The keys whose payload came, was replaced or left since the last call.
    public string[] TakeChanged()
    {
        string[] changed = [.. _changed];
        _changed.Clear();
        return changed;
    }

    // Bot: Null when nothing is under the key.
    public byte[]? Copy(string key)
    {
        if (!_payloads.ContainsKey(key)) return null;
        if (CopyListed(key) is byte[] payload) return payload;

        // Bot: A payload is freed as it is replaced, so one that is gone has a successor in a newer directory.
        Refresh();
        return CopyListed(key);
    }

    public void Close() => _directory.Close();

    private void Relist(MemoryMappedViewAccessor directory)
    {
        var listed = new Dictionary<string, Payload>();
        int at = OffEntries;
        for (int left = directory.ReadInt32(OffEntryCount); left > 0; left--)
        {
            var key = new byte[directory.ReadInt32(at + EntryKeyLength)];
            directory.ReadArray(at + EntryKey, key, 0, key.Length);
            listed[Encoding.UTF8.GetString(key)] = new Payload(directory.ReadUInt32(at + EntryPayloadId), directory.ReadInt32(at + EntryLength));
            at += EntryKey + key.Length;
        }

        foreach ((string key, Payload known) in _payloads)
        {
            if (!listed.TryGetValue(key, out Payload now) || now != known) _changed.Add(key);
        }
        foreach (string key in listed.Keys)
        {
            if (!_payloads.ContainsKey(key)) _changed.Add(key);
        }
        _payloads = listed;
    }

    private byte[]? CopyListed(string key)
    {
        if (!_payloads.TryGetValue(key, out Payload payload)) return null;

        using MemoryMappedViewAccessor? section = GenerationalSectionReader.OpenExisting($"{name}_{_directory.Session}_p{payload.Id}", payload.Length);
        if (section is null) return null;

        var bytes = new byte[payload.Length];
        section.ReadArray(0, bytes, 0, bytes.Length);
        return bytes;
    }
}
