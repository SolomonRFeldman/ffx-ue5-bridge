using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 FFX's settings after each of its updates, and makes the changes UE5 asks for, also while paused.
[FhLoad(FhGameId.FFX)]
public sealed class ConfigModule : FhModule
{
    private readonly StateSender<ConfigRecord>   _channel = Ue5Channels.SendState<ConfigRecord>("ffx.config");
    private readonly EventReceiver<ConfigChange> _changes = Ue5Channels.ReceiveEvents<ConfigChange>("ffx.config.change");

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        _changes.Received += Change;
        return true;
    }

    private void Send() => _channel.Set(FfxConfig.Read());

    private void Change(ConfigChange change)
    {
        FfxConfig.Write(change);
        Send();
    }
}
