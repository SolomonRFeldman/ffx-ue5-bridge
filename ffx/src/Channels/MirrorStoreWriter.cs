using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Linq;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Keyed payloads in shared memory for the plugin's FFXMirrorStoreReader.h. Each payload has its own section
// {store}_{session}_p{id}; a directory of every key, replaced whole on Commit, names the current ones.
internal sealed class MirrorStoreWriter
{
    private const uint LayoutVersion = 3;

    private const int OffEntryCount = 0;
    private const int OffEntries    = 16;

    private const int EntryPayloadId = 0;
    private const int EntryLength    = 4;
    private const int EntryKeyLength = 8;
    private const int EntryKey       = 12;

    private sealed record Payload(uint Id, int Length, byte[] Key, MemoryMappedFile Section);

    private readonly string                      _name;
    private readonly GenerationalSection         _directory;
    private readonly Dictionary<string, Payload> _payloads = new();
    private readonly List<MemoryMappedFile>      _unlisted = new();

    // Bot: Starts elsewhere each time FFX does, as the reader tells a replaced piece by its id.
    private uint _lastPayloadId = (uint)Random.Shared.Next(1 << 30);
    private bool _changed;

    public MirrorStoreWriter(string name)
    {
        _name      = name;
        _directory = new GenerationalSection(name, LayoutVersion);
    }

    public bool IsOpen => _directory.IsOpen;

    // Bot: Commits the empty directory, so the plugin learns of the restart before the first payload.
    public void Open(FhLogger logger)
    {
        _directory.Open(logger);
        if (!_directory.IsOpen) return;

        _changed = true;
        Commit();
    }

    public void Publish(string key, byte[] payload)
    {
        byte[] keyBytes = Encoding.UTF8.GetBytes(key);
        uint id = ++_lastPayloadId;
        MemoryMappedFile section = MemoryMappedFile.CreateNew($"{_name}_{_directory.Session}_p{id}", payload.Length);
        try
        {
            using MemoryMappedViewAccessor view = section.CreateViewAccessor(0, payload.Length, MemoryMappedFileAccess.ReadWrite);
            view.WriteArray(0, payload, 0, payload.Length);
        }
        catch
        {
            section.Dispose();
            throw;
        }

        Unlist(key);
        _payloads[key] = new Payload(id, payload.Length, keyBytes, section);
        _changed = true;
    }

    public void Withdraw(string key)
    {
        if (Unlist(key)) _changed = true;
    }

    // Bot: Lists the payloads as they now stand in a new directory, then frees those it no longer lists.
    public void Commit()
    {
        if (!_changed) return;

        _directory.Replace(OffEntries + _payloads.Values.Sum(payload => EntryKey + payload.Key.Length));
        _directory.WriteUInt32(OffEntryCount, (uint)_payloads.Count);

        int at = OffEntries;
        foreach (Payload payload in _payloads.Values)
        {
            _directory.WriteUInt32(at + EntryPayloadId, payload.Id);
            _directory.WriteUInt32(at + EntryLength,    (uint)payload.Length);
            _directory.WriteUInt32(at + EntryKeyLength, (uint)payload.Key.Length);
            _directory.WriteBytes (at + EntryKey, payload.Key, payload.Key.Length);
            at += EntryKey + payload.Key.Length;
        }

        _directory.Publish();
        _changed = false;

        foreach (MemoryMappedFile section in _unlisted) section.Dispose();
        _unlisted.Clear();
    }

    private bool Unlist(string key)
    {
        if (!_payloads.Remove(key, out Payload? payload)) return false;

        _unlisted.Add(payload.Section);
        return true;
    }
}
