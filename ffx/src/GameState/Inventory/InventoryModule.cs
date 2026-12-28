using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 what the party carries and wears after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class InventoryModule : FhModule
{
    private readonly StateSender<InventoryRecord> _inventoryChannel = Ue5Channels.SendState<InventoryRecord>("ffx.inventory");
    private readonly StateSender<GearRecord>      _gearChannel      = Ue5Channels.SendState<GearRecord>("ffx.inventory.gear");

    private readonly GearSource _gear = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        // Bot: The gear's names are in tables FFX loads with them.
        if (!FfxTables.AreLoaded) return;

        _inventoryChannel.Set(InventorySource.Read());
        if (_gear.ReadChanged() is GearRecord gear) _gearChannel.Set(gear);
    }
}
