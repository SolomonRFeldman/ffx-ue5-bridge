using System;
using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

/// <summary>
///     Bot: Named values traded with a mod's code in UE5, which uses the UFFXChannelSubsystem there.
///     <para>
///         A value is a struct: its public fields, or a record struct's properties, cross by name. Numbers, bools, enums,
///         strings, arrays, lists and structs of them can cross. A name starts with the mod's id, as in "blitz-hud.match",
///         and has one owner. Open each channel once, as in a module's init, and use it on FFX's game thread.
///     </para>
///     <para>
///         What is set or added anywhere in FFX's update, up to its last PostUpdate handler, UE5 has in the frame that
///         shows that update. What UE5 sent is here before the next update's PreUpdate.
///     </para>
/// </summary>
public static class Ue5Channels
{
    private static readonly FhLogger _logger = new("FfxUe5.Channels.log");
    private static readonly FfxEndpoint _ffx = new(_logger);
    private static readonly Ue5Endpoint _ue5 = new(_logger);

    private static readonly HashSet<string> _sent = [];
    private static readonly HashSet<string> _received = [];
    private static readonly List<(string Name, IOutgoingChannel Channel)> _outgoing = [];
    private static readonly List<IncomingChannel> _incoming = [];
    private static readonly ChannelFailures _sendFailures = new(_logger, "send");
    private static readonly ChannelFailures _receiveFailures = new(_logger, "receive");

    /// <summary>Bot: Opens a channel for the latest value of something.</summary>
    public static StateChannel<T> State<T>(string name) where T : struct
        => Send(name, new StateChannel<T>(OpenSection<T>(name, ChannelKind.State)));

    /// <summary>Bot: Opens a channel for what happens in each update.</summary>
    public static MomentsChannel<T> Moments<T>(string name) where T : struct
        => Send(name, new MomentsChannel<T>(OpenSection<T>(name, ChannelKind.Moments)));

    /// <summary>Bot: Opens a channel for large pieces by key.</summary>
    public static StoreChannel<T> Store<T>(string name) where T : struct
    {
        ChannelSection? description = OpenSection<T>(name, ChannelKind.Store);
        if (description is null) return new StoreChannel<T>(_logger, null, null);

        var store = new MirrorStore(ChannelLayout.StoreName(_ffx.Session, name));
        return Send(name, new StoreChannel<T>(_logger, description, store));
    }

    /// <summary>Bot: Follows the latest value UE5 sets with SetState.</summary>
    public static ReceivedState<T> StateFromUe5<T>(string name) where T : struct
    {
        var incoming = new IncomingState<T>(_logger, name);
        Receive<T>(name, incoming);
        return incoming.State;
    }

    /// <summary>Bot: Calls the handler with each message UE5 sends, in order, as FFX's next step begins, also while paused.</summary>
    public static void Receive<T>(string name, Action<T> handler) where T : struct
        => Receive<T>(name, new IncomingMessages<T>(_logger, name, _ffx.Session, handler));

    // Bot: Game thread, as FFX's step begins.
    internal static void ReceiveFromUe5()
    {
        if (!TryFollowUe5()) return;

        uint revision = _ue5.Revision;
        // Bot: By index, as a handler may open a channel.
        for (int index = 0; index < _incoming.Count; index++)
        {
            IncomingChannel channel = _incoming[index];
            try
            {
                channel.Follow(_ue5.Session);
                channel.Refresh(revision);
                _receiveFailures.Forget(channel.Name);
            }
            catch (Exception problem) { _receiveFailures.Report(channel.Name, problem); }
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
            _receiveFailures.Report(Session, problem);
            return false;
        }
    }

    // Bot: Game thread, after an update's last PostUpdate handler and before UE5 is told it's done.
    internal static void SendToUe5(uint frameId)
    {
        foreach ((string name, IOutgoingChannel channel) in _outgoing)
        {
            try
            {
                channel.Flush(frameId);
                _sendFailures.Forget(name);
            }
            catch (Exception problem) { _sendFailures.Report(name, problem); }
        }
    }

    private static TChannel Send<TChannel>(string name, TChannel channel) where TChannel : IOutgoingChannel
    {
        _outgoing.Add((name, channel));
        return channel;
    }

    private static void Receive<T>(string name, IncomingChannel channel)
    {
        try { ValueDecoder.Check<T>(); }
        catch (NotSupportedException problem)
        {
            _logger.Error($"[channels] '{name}' can't receive {typeof(T).Name}: {problem.Message}");
            return;
        }
        if (!TryClaim(name, _received)) return;

        _incoming.Add(channel);
    }

    // Bot: Null, with an error in the log, when the channel can't be opened; what it's then given goes nowhere.
    private static ChannelSection? OpenSection<T>(string name, ChannelKind kind)
    {
        ValueShape shape;
        try { shape = ValueShape.Of(typeof(T)); }
        catch (NotSupportedException problem)
        {
            _logger.Error($"[channels] '{name}' can't send {typeof(T).Name}: {problem.Message}");
            return null;
        }
        if (!TryClaim(name, _sent)) return null;

        ValueEncoder<T>.Prepare();
        return new ChannelSection(_logger, _ffx.Session, name, kind, shape, _ffx.AnnounceChannel);
    }

    private static bool TryClaim(string name, HashSet<string> claimed)
    {
        int dot = name.IndexOf('.');
        if (dot <= 0 || dot == name.Length - 1 || name.Contains('\\'))
        {
            _logger.Error($"[channels] '{name}' isn't a channel name; start it with the mod's id, as in blitz-hud.match");
            return false;
        }
        if (claimed.Add(name)) return true;

        _logger.Error($"[channels] '{name}' is already open; a channel has one owner, which opens it once");
        return false;
    }
}
