using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 which of FFX's menus are open and what the player picks from after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class MenuModule : FhModule
{
    private readonly StateSender<MenuRecord> _channel = Ue5Channels.SendState<MenuRecord>("ffx.menu");
    private readonly MenuSource _menu = new(Lists);

    // Bot: Shared with the game harness, as reading the save screen takes hooks.
    internal static MenuLists Lists { get; } = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        Lists.Install(this, _logger);
        GameUpdate.Ended += () => _channel.Set(_menu.Read());
        return true;
    }
}
