using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 the lines and choices FFX shows and the voice it plays after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class DialogueModule : FhModule
{
    private readonly StateSender<DialogueRecord> _dialogueChannel = Ue5Channels.SendState<DialogueRecord>("ffx.dialogue");
    private readonly StateSender<VoiceRecord>    _voiceChannel    = Ue5Channels.SendState<VoiceRecord>("ffx.dialogue.voice");

    private readonly DialogueSource _dialogue = new();
    private readonly VoiceSource    _voice    = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _voice.Install(this, _logger);
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        _dialogueChannel.Set(_dialogue.Read());
        _voiceChannel.Set(_voice.Read());
    }
}
