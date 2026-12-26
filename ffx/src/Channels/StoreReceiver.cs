using System;
using System.Collections.Generic;
using System.IO;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: Large pieces UE5 keeps by key. Each is read from shared memory when asked for. Game thread only.</summary>
public sealed class StoreReceiver<T> where T : struct
{
    /// <summary>
    ///     Bot: The piece under this key came, was replaced or left. Raised as FFX's next step begins, also while paused, and
    ///     for every key once UE5 stops playing.
    /// </summary>
    public event Action<string>? Changed;

    internal Func<string, T?>? Read { get; set; }
    internal MirrorStoreReader? Store { get; set; }
    internal Action<string>? Handlers => Changed;

    public IReadOnlyCollection<string> Keys => Store?.Keys ?? [];

    /// <summary>Bot: False when UE5 keeps nothing under the key.</summary>
    public bool TryGet(string key, out T piece)
    {
        T? found = Read?.Invoke(key);
        piece = found.GetValueOrDefault();
        return found.HasValue;
    }
}

internal sealed class IncomingStore<T> : IncomingChannel where T : struct
{
    private Func<ValueReader, T>? _decode;

    public StoreReceiver<T> Receiver { get; } = new();

    public IncomingStore(FhLogger logger, string name) : base(logger, name, ChannelKind.Store) => Receiver.Read = Read;

    protected override void MatchTo(ValueShape shape) => _decode = ValueDecoder.For<T>(shape);

    protected override void Receive(ChannelSectionReader section, uint lastSend)
    {
        Receiver.Store ??= new MirrorStoreReader(ChannelLayout.StoreName(Sender, Name));
        Receiver.Store.Refresh();
        Raise(Receiver.Store.TakeChanged());
    }

    protected override void Forget()
    {
        if (Receiver.Store is not MirrorStoreReader store) return;

        Receiver.Store = null;
        store.Close();
        Raise([.. store.Keys]);
    }

    private T? Read(string key)
    {
        if (Receiver.Store?.Copy(key) is not byte[] bytes) return null;

        try { return _decode!(new ValueReader(bytes)); }
        catch (InvalidDataException problem)
        {
            Logger.Error($"[channels] can't read '{Name}' piece {key} from UE5: {problem.Message}");
            return null;
        }
    }

    private void Raise(string[] keys)
    {
        foreach (string key in keys) ChannelHandlers.Raise(Receiver.Handlers, handler => handler(key), Logger, Name);
    }
}
