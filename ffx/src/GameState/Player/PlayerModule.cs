using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: The channel ffx.player.
internal readonly record struct PlayerRecord(bool HeldByScript);

// Bot: Sends UE5 whether a field script holds the player after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class PlayerModule : FhModule
{
    private readonly StateSender<PlayerRecord> _channel = Ue5Channels.SendState<PlayerRecord>("ffx.player");

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += () => _channel.Set(new PlayerRecord(ScriptTakeover.IsActive()));
        return true;
    }
}
