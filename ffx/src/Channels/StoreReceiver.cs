using System;
using System.Collections.Generic;
using System.IO;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: Large pieces UE5 keeps by key. Each is read from shared memory when asked for. Game thread only.</summary>
public sealed class StoreReceiver<T> where T : struct
{
    private readonly FhLogger _logger;
    private readonly string _name;
    private Action<string>? _handlers;

    internal StoreReceiver(FhLogger logger, string name)
    {
        _logger = logger;
        _name   = name;
    }

    /// <summary>
    ///     Bot: The piece under this key came, was replaced or left. Raised as FFX's next step begins, once every
    ///     channel is read, also while paused, and for every key once UE5 stops playing. A handler is called as it subscribes
    ///     for each key there already.
    /// </summary>
    public event Action<string>? Changed
    {
        add
        {
            _handlers += value;
            Raise(value, [.. Keys]);
        }
        remove => _handlers -= value;
    }

    internal Func<string, T?>? Read { get; set; }
    internal MirrorStoreReader? Store { get; set; }

    public IReadOnlyCollection<string> Keys => Store?.Keys ?? [];

    /// <summary>Bot: False when UE5 keeps nothing under the key.</summary>
    public bool TryGet(string key, out T piece)
    {
        T? found = Read?.Invoke(key);
        piece = found.GetValueOrDefault();
        return found.HasValue;
    }

    internal void RaiseChanged(string[] keys) => Raise(_handlers, keys);

    private void Raise(Action<string>? handlers, string[] keys)
    {
        foreach (string key in keys) ChannelHandlers.Raise(handlers, handler => handler(key), _logger, _name);
    }
}

internal sealed class IncomingStore<T> : IncomingChannel where T : struct
{
    private readonly HashSet<string> _changed = [];
    private readonly HashSet<string> _unreadable = [];
    private Func<ValueReader, T>? _decode;

    public StoreReceiver<T> Receiver { get; }

    public IncomingStore(FhLogger logger, string name) : base(logger, name, ChannelKind.Store)
        => Receiver = new StoreReceiver<T>(logger, name) { Read = Read };

    public override void Raise()
    {
        if (_changed.Count == 0) return;

        string[] keys = [.. _changed];
        _changed.Clear();
        Receiver.RaiseChanged(keys);
    }

    protected override void MatchTo(ValueShape shape) => _decode = ValueDecoder.For<T>(shape);

    protected override void Receive(ChannelSectionReader section, uint lastSend)
    {
        Receiver.Store ??= new MirrorStoreReader(ChannelLayout.StoreName(Sender, Name));
        Receiver.Store.Refresh();
        _changed.UnionWith(Receiver.Store.TakeChanged());
    }

    protected override void Forget()
    {
        if (Receiver.Store is not MirrorStoreReader store) return;

        Receiver.Store = null;
        _unreadable.Clear();
        store.Close();
        _changed.UnionWith(store.Keys);
    }

    private T? Read(string key)
    {
        if (Receiver.Store?.Copy(key) is not byte[] bytes) return null;

        try { return _decode!(new ValueReader(bytes)); }
        catch (InvalidDataException problem)
        {
            if (_unreadable.Add(key)) Logger.Error($"[channels] can't read '{Name}' piece {key} from UE5: {problem.Message}");
            return null;
        }
    }
}
