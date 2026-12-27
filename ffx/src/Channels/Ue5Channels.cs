using System;
using System.Collections.Generic;
using System.Linq;

using Fahrenheit;

namespace FfxUe5;

/// <summary>
///     Bot: Named values traded with a mod's code in UE5, which makes the same calls on the UFFXChannelSubsystem there.
///     <para>
///         A value is a struct: its public fields, or a record struct's properties, cross by name. Numbers, bools, enums,
///         strings, arrays, lists and structs of them can cross. A name starts with the mod's id, as in "blitz-hud.match".
///         Open channels in a module's init, and use them on FFX's game thread. Names starting with "ffx." are the bridge's.
///     </para>
///     <para>
///         What is set or sent anywhere in FFX's update, up to its last PostUpdate handler, UE5 has in the frame that
///         shows that update, and what a handler sets while FFX is paused, right after. What UE5 sent is here before the next
///         update's PreUpdate.
///     </para>
/// </summary>
public static class Ue5Channels
{
    private static readonly FhLogger _logger = new("FfxUe5.Channels.log");
    private static readonly OwnEndpoint _ffx = new(_logger);
    private static readonly RemoteEndpoint _ue5 = new(_logger);

    private static readonly Dictionary<string, IOutgoingChannel> _outgoing = [];
    private static readonly List<IncomingChannel> _incoming = [];
    private static readonly ChannelFailures _sendFailures = new(_logger, "send");
    private static readonly ChannelFailures _receiveFailures = new(_logger, "receive");

    /// <summary>Bot: The latest value of something.</summary>
    public static StateSender<T> SendState<T>(string name) where T : struct
        => Send<T, StateSender<T>>(name, ChannelKind.State, section => new StateSender<T>(section));

    /// <summary>Bot: What happens, one by one.</summary>
    public static EventSender<T> SendEvents<T>(string name) where T : struct
        => Send<T, EventSender<T>>(name, ChannelKind.Event, section => new EventSender<T>(section, _ue5));

    /// <summary>Bot: Large pieces by key.</summary>
    public static StoreSender<T> SendStore<T>(string name) where T : struct
        => Send<T, StoreSender<T>>(name, ChannelKind.Store,
            section => new StoreSender<T>(_logger, section, section is null ? null : new MirrorStoreWriter(ChannelLayout.StoreName(_ffx.Session, name))));

    /// <summary>Bot: The latest value UE5 sets.</summary>
    public static StateReceiver<T> ReceiveState<T>(string name) where T : struct
        => Receive<T, IncomingState<T>>(name, () => new IncomingState<T>(_logger, name)).Receiver;

    /// <summary>Bot: What happens in UE5, one by one.</summary>
    public static EventReceiver<T> ReceiveEvents<T>(string name) where T : struct
        => Receive<T, IncomingEvents<T>>(name, () => new IncomingEvents<T>(_logger, name, _ffx.Session)).Receiver;

    /// <summary>Bot: Large pieces UE5 keeps by key.</summary>
    public static StoreReceiver<T> ReceiveStore<T>(string name) where T : struct
        => Receive<T, IncomingStore<T>>(name, () => new IncomingStore<T>(_logger, name)).Receiver;

    // Bot: Game thread, as FFX's step begins.
    internal static void ReceiveFromUe5()
    {
        GameThread.Mark();
        if (!TryFollowUe5()) return;

        uint revision = _ue5.Revision;
        uint lastSend = _ue5.LastSend;
        foreach (IncomingChannel channel in _incoming) Refresh(channel, revision, lastSend);

        // Bot: Once all are read, so a handler finds every channel at the same update. By index, as one may open a channel.
        for (int index = 0; index < _incoming.Count; index++) _incoming[index].Raise();
    }

    private static void Refresh(IncomingChannel channel, uint revision, uint lastSend)
    {
        try
        {
            channel.Follow(_ue5.Session, lastSend);
            channel.Refresh(revision, lastSend);
            _receiveFailures.Forget(channel);
        }
        catch (Exception problem) { _receiveFailures.Report(channel, channel.Name, problem); }
    }

    // Bot: Game thread, as a step ends: after the last PostUpdate handler of its update, if it had one, and before UE5 is told.
    internal static void SendToUe5()
    {
        uint send = _ffx.BeginSend();
        foreach ((string name, IOutgoingChannel channel) in _outgoing)
        {
            try
            {
                channel.Flush(send);
                _sendFailures.Forget(channel);
            }
            catch (Exception problem) { _sendFailures.Report(channel, name, problem); }
        }
    }

    // Bot: False when Windows won't say whether UE5 still runs, as when only UE5 runs as administrator.
    private static bool TryFollowUe5()
    {
        const string Session = "UE5's session";
        try
        {
            _ue5.Follow();
            _receiveFailures.Forget(Session);
            return true;
        }
        catch (Exception problem)
        {
            _receiveFailures.Report(Session, Session, problem);
            return false;
        }
    }

    // Bot: The channel open under the name already, when it sends the same. With an error in the log, one that sends nothing
    // when it can't be opened.
    private static TSender Send<T, TSender>(string name, ChannelKind kind, Func<ChannelSectionWriter?, TSender> make) where TSender : class, IOutgoingChannel
    {
        if (!CanOpen(name) || !IsNameFree<T>(name)) return make(null);
        if (_outgoing.TryGetValue(name, out IOutgoingChannel? known))
        {
            if (known is TSender same) return same;
            _logger.Error($"[channels] '{name}' already sends something else, so it can't send {Describe<T>()}; give one of them another name");
            return make(null);
        }

        ValueShape shape;
        try { shape = ValueShape.Of(typeof(T)); }
        catch (NotSupportedException problem)
        {
            _logger.Error($"[channels] '{name}' can't send {Describe<T>()}: {problem.Message}");
            return make(null);
        }
        ValueEncoder<T>.Prepare();

        TSender sender = make(new ChannelSectionWriter(_logger, _ffx.Session, name, kind, shape, _ffx.AnnounceChannel));
        _outgoing.Add(name, sender);
        return sender;
    }

    // Bot: The channel already received as the same, if there is one, holding what UE5 has sent by now. With an error in the
    // log, one that never receives when it can't be opened.
    private static TIncoming Receive<T, TIncoming>(string name, Func<TIncoming> make) where TIncoming : IncomingChannel
    {
        if (!CanOpen(name)) return make();
        if (_incoming.OfType<TIncoming>().FirstOrDefault(channel => channel.Name == name) is TIncoming known) return known;

        TIncoming incoming = make();
        try { ValueDecoder.Check<T>(); }
        catch (NotSupportedException problem)
        {
            _logger.Error($"[channels] '{name}' can't receive {Describe<T>()}: {problem.Message}");
            return incoming;
        }
        _incoming.Add(incoming);
        if (_ue5.Session != 0) Refresh(incoming, _ue5.Revision, _ue5.LastSend);
        incoming.Raise();
        return incoming;
    }

    // Bot: With the mod's name, as two mods may have picked one channel name.
    private static string Describe<T>() => $"{typeof(T).FullName} of {typeof(T).Assembly.GetName().Name}";

    // Bot: The bridge's names carry its own structs alone, so a mod can't take one over.
    private static bool IsNameFree<T>(string name)
    {
        if (!name.StartsWith("ffx.", StringComparison.OrdinalIgnoreCase) || typeof(T).Assembly == typeof(Ue5Channels).Assembly) return true;

        _logger.Error($"[channels] {Describe<T>()} can't be sent as '{name}': names starting with ffx. are the bridge's; start it with the mod's id");
        return false;
    }

    private static bool CanOpen(string name)
    {
        if (!GameThread.IsCurrent)
        {
            _logger.Error($"[channels] '{name}' can't be opened off FFX's game thread; open it in a module's init");
            return false;
        }

        int dot = name.IndexOf('.');
        if (dot > 0 && dot < name.Length - 1 && !name.Contains('\\')) return true;

        _logger.Error($"[channels] '{name}' isn't a channel name; start it with the mod's id, as in blitz-hud.match");
        return false;
    }
}
