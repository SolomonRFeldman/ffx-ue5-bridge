using System.Collections.Generic;
using System.IO;

using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

// Bot: Publishes the lighting FFX gives its characters to UE5 after every game update: the room's rig, its character
// fog and the point lights its scripts place, and, whenever the walkmesh changes, the shade FFX paints on it. Nothing
// is published until the renderer has a rig.
[FhLoad(FhGameId.FFX)]
public sealed class RoomLightsSyncModule : FhModule
{
    private readonly List<FfxRoomLight>      _lights = new();
    private readonly List<FfxShadedTriangle> _shade = new();
    private RoomLightsChannel? _channel;
    private RoomShadeChannel?  _shadeChannel;
    private (nint Triangles, nint Vertices, int Count, float Scale, bool Shaded)? _shadeIdentity;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel = new RoomLightsChannel(_logger);
        _shadeChannel = new RoomShadeChannel(_logger);
        FhApi.Events.Common.GameLoop.PostUpdate.subscribe(on_post_update);
        return true;
    }

    private void on_post_update(UpdateLoopEventArgs e)
    {
        if (FfxRoomRig.Read() is not { } rig) return;

        FfxRoomLight.ReadEnabled(_lights);
        _channel!.Publish(rig, FfxRoomFog.Read(), _lights);

        var shadeIdentity = FfxWalkmeshShade.Identity();
        if (shadeIdentity == _shadeIdentity) return;
        _shadeIdentity = shadeIdentity;
        FfxWalkmeshShade.Read(_shade);
        _shadeChannel!.Publish(_shade);
    }
}
