using System.Collections.Generic;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Publishes the lighting FFX gives its characters to UE5 after every game update: the room's rig, its character
// fog, how lit the player's spot is once it rests in the room (RoomSpotLight) and the point lights its scripts place. Nothing is
// published until the renderer has a rig.
[FhLoad(FhGameId.FFX)]
public sealed class RoomLightsSyncModule : FhModule
{
    private readonly List<FfxRoomLight> _lights = new();
    private RoomLightsChannel? _channel;
    private readonly RoomSpotLight _spotLight = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel = new RoomLightsChannel(_logger);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private unsafe void on_post_update(UpdateLoopEventArgs e)
    {
        if (FfxRoomRig.Read() is not { } rig) return;

        _spotLight.Update(Fahrenheit.FFX.Globals.save_data->current_room_id, FfxPlayerSpotLight.Read());
        FfxRoomLight.ReadEnabled(_lights);
        _channel!.Publish(rig, FfxRoomFog.Read(), _spotLight.Value, _lights);
    }
}
