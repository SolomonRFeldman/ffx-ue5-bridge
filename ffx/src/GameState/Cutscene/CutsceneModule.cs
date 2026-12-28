using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 the movie FFX plays after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class CutsceneModule : FhModule
{
    private readonly StateSender<MovieRecord> _channel = Ue5Channels.SendState<MovieRecord>("ffx.cutscene");
    private readonly MovieSource _movie = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += () => _channel.Set(_movie.Read());
        return true;
    }
}
