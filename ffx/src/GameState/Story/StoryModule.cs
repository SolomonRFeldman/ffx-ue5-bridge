using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 how far the story is, and the save itself, after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class StoryModule : FhModule
{
    private readonly StateSender<StoryRecord> _storyChannel = Ue5Channels.SendState<StoryRecord>("ffx.story");
    private readonly StateSender<SaveRecord>  _saveChannel  = Ue5Channels.SendState<SaveRecord>("ffx.story.save");

    private readonly StorySource _story = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        _storyChannel.Set(_story.ReadStory());
        _saveChannel.Set(_story.ReadSave());
    }
}
