using System;
using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: One channel UE5 sends, followed from play session to play session. Game thread only.
internal abstract class IncomingChannel(FhLogger logger, string name, ChannelKind kind)
{
    // Bot: About ten seconds of UE5's sends, by when a mod in both games has opened its channels in both.
    private const uint SendsUntilMissed = 300;

    private ChannelSectionReader? _section;
    private uint _followedAtSend;
    private bool _missed;
    private uint _lookedAtRevision;
    private bool _matched;
    private bool _refused;

    public    string   Name   { get; } = name;
    protected FhLogger Logger { get; } = logger;

    // Bot: The session of the game that sends it, 0 while none does.
    protected uint Sender { get; private set; }

    public void Follow(uint sender, uint lastSend)
    {
        if (sender == Sender) return;

        _section?.Close();
        _section = sender == 0 ? null : new ChannelSectionReader(sender, Name);
        _lookedAtRevision = 0;
        _matched = _refused = _missed = false;
        _followedAtSend = lastSend;
        Sender = sender;
        Forget();
    }

    // Bot: Takes what was sent since, for Raise to hand on. Revision counts the channels its sender has opened.
    public void Refresh(uint revision, uint lastSend)
    {
        if (_section is null || _refused) return;
        if (!_section.IsFound && _lookedAtRevision == revision)
        {
            ReportMissing(lastSend);
            return;
        }

        bool open = _section.Refresh();
        _lookedAtRevision = revision;
        if (!open) return;

        try
        {
            if (!_matched) Match(_section);
            _matched = true;
            Receive(_section, lastSend);
        }
        catch (Exception problem) when (problem is ValueMismatchException or InvalidDataException)
        {
            _refused = true;
            Forget();
            Logger.Error($"[channels] can't read '{Name}' from UE5: {problem.Message}");
        }
    }

    // Bot: Tells the handlers what changed since the last call.
    public abstract void Raise();

    protected abstract void MatchTo(ValueShape shape);
    protected abstract void Receive(ChannelSectionReader section, uint lastSend);
    protected abstract void Forget();

    private void ReportMissing(uint lastSend)
    {
        if (_missed || lastSend - _followedAtSend < SendsUntilMissed) return;

        _missed = true;
        Logger.Warning($"[channels] nothing in UE5 sends '{Name}'; is the mod's UE5 half installed, and does it use this name?");
    }

    private void Match(ChannelSectionReader section)
    {
        if (section.Kind != kind) throw new ValueMismatchException($"it holds {section.Kind.ToString().ToLowerInvariant()}, not {kind.ToString().ToLowerInvariant()}");
        MatchTo(ValueShape.Read(new ValueReader(section.Shape)));
    }
}
