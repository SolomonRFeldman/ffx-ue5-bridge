using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 the music FFX has on and the sound effects it starts, after each of its updates.
[FhLoad(FhGameId.FFX)]
public sealed class SoundModule : FhModule
{
    // Bot: DAT_0132ff5c, what FUN_008863f0 answers: below zero with none on.
    private const nint TrackRva = 0xF2FF5C;

    private readonly StateSender<MusicRecord>        _musicChannel   = Ue5Channels.SendState<MusicRecord>("ffx.sound.music");
    private readonly EventSender<SoundEffectStarted> _effectsChannel = Ue5Channels.SendEvents<SoundEffectStarted>("ffx.sound.effects");

    private readonly SoundEffectStarts _effects = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return _effects.Install(this);
    }

    private void Send()
    {
        int track = FhUtil.get_at<int>(TrackRva);
        _musicChannel.Set(new MusicRecord(track < 0 ? MusicRecord.NoTrack : track));
        foreach (SoundEffectStarted started in _effects.TakeAll()) _effectsChannel.Send(started);
    }
}
