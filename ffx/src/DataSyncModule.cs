using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Publishes the scene FFX has installed to UE5, and whether a field script holds the player, every frame.
[FhLoad(FhGameId.FFX)]
public sealed class DataSyncModule : FhModule
{
    private readonly StateSender<SceneIdentity> _channel = Ue5Channels.SendState<SceneIdentity>("ffx.scene");

    private SceneIdentitySource? _identity;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _identity = new SceneIdentitySource(_logger);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_post_update(UpdateLoopEventArgs e) => _channel.Set(_identity!.Read());
}
