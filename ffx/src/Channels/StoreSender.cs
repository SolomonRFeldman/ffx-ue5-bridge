using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;

using Fahrenheit;

namespace FfxUe5;

/// <summary>
///     Bot: Large pieces by key that rarely change, such as skeletons. They take none of FFX's address space once set. Game
///     thread only.
/// </summary>
public sealed class StoreSender<T> : IOutgoingChannel where T : struct
{
    private readonly FhLogger _logger;
    private readonly MirrorStoreWriter? _store;
    private readonly ChannelSectionWriter? _description; // Bot: its shared memory lasts only while it is held
    private readonly ValueWriter _piece = new();
    private readonly Dictionary<string, byte[]> _hashes = [];
    private readonly Dictionary<string, byte[]> _unsent = [];

    internal StoreSender(FhLogger logger, ChannelSectionWriter? description, MirrorStoreWriter? store)
    {
        _logger      = logger;
        _description = description;
        _store       = store;
    }

    /// <summary>Bot: Keeps a piece under a key, in place of the one there. An equal one changes nothing.</summary>
    public void Set(string key, T piece)
    {
        if (_store is null || !_description!.IsOnGameThread()) return;

        _piece.Reset();
        ValueEncoder<T>.Write(_piece, piece);
        byte[] hash = SHA256.HashData(_piece.Written);
        if (_hashes.TryGetValue(key, out byte[]? known) && known.AsSpan().SequenceEqual(hash)) return;

        _unsent[key] = _piece.Written.ToArray();
        _hashes[key] = hash;
    }

    /// <summary>Bot: Lets go of the piece under a key.</summary>
    public void Remove(string key)
    {
        if (_store is null || !_description!.IsOnGameThread() || !_hashes.Remove(key)) return;

        _unsent.Remove(key);
        _store.Withdraw(key);
    }

    void IOutgoingChannel.Flush(uint send)
    {
        if (_store is null) return;

        _description!.EnsurePublished();
        Open(_store);
        Exception? problem = PublishUnsent(_store);
        _store.Commit();
        if (problem is not null) throw new IOException("a piece couldn't be published", problem);
    }

    private void Open(MirrorStoreWriter store)
    {
        if (store.IsOpen) return;

        store.Open(_logger);
        if (!store.IsOpen) throw new IOException("no room for its directory");
    }

    // Bot: One that can't be published waits for the next update and holds up no other.
    private Exception? PublishUnsent(MirrorStoreWriter store)
    {
        Exception? problem = null;
        foreach ((string key, byte[] piece) in _unsent)
        {
            try
            {
                store.Publish(key, piece);
                _unsent.Remove(key);
            }
            catch (Exception failure) { problem = failure; }
        }
        return problem;
    }
}
