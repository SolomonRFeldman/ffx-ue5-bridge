using System.Collections.Generic;
using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 the level FFX has loaded, its ground, lighting and wind, and the level it is about to load, after each of FFX's
// updates.
[FhLoad(FhGameId.FFX)]
public sealed class LevelModule : FhModule
{
    private readonly StateSender<LevelRecord>    _levelChannel    = Ue5Channels.SendState<LevelRecord>("ffx.level");
    private readonly StateSender<GroundRecord>   _groundChannel   = Ue5Channels.SendState<GroundRecord>("ffx.level.ground");
    private readonly StateSender<LightingRecord> _lightingChannel = Ue5Channels.SendState<LightingRecord>("ffx.level.lighting");
    private readonly StateSender<FfxWind>        _windChannel     = Ue5Channels.SendState<FfxWind>("ffx.level.wind");

    private readonly LevelSource         _level       = new();
    private readonly GroundSource        _ground      = new();
    private readonly List<FfxLevelLight> _pointLights = [];

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        if (_level.Read() is LevelRecord level) _levelChannel.Set(level);
        if (_ground.TryReadChanged(out GroundRecord ground)) _groundChannel.Set(ground);
        SendLighting();
        _windChannel.Set(FfxWind.Read());
    }

    private void SendLighting()
    {
        if (FfxLevelRig.Read() is not FfxLevelRig rig) return;

        FfxLevelLight.ReadEnabled(_pointLights);
        _lightingChannel.Set(new LightingRecord([rig.First, rig.Second, rig.Third], rig.Ambient, FfxLevelFog.Read(), _pointLights));
    }
}
