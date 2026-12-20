using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Publishes FFX's global wind to UE5 after every game update.
[FhLoad(FhGameId.FFX)]
public sealed class WindSyncModule : FhModule
{
    private WindChannel? _channel;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel = new WindChannel(_logger);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_post_update(UpdateLoopEventArgs e) => _channel!.Publish(FfxWind.Read());
}
