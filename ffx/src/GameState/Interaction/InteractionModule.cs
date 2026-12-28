using System;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Sends UE5 what the player can talk to, open and use, after each of FFX's updates, and each treasure FFX gives.
[FhLoad(FhGameId.FFX)]
public sealed class InteractionModule : FhModule
{
    private readonly StateSender<InteractionRecord>        _nowChannel      = Ue5Channels.SendState<InteractionRecord>("ffx.interaction");
    private readonly StateSender<InteractablesRecord>      _thingsChannel   = Ue5Channels.SendState<InteractablesRecord>("ffx.interaction.things");
    private readonly StateSender<InteractablePlacesRecord> _placesChannel   = Ue5Channels.SendState<InteractablePlacesRecord>("ffx.interaction.places");
    private readonly EventSender<TreasureReceived>         _treasureChannel = Ue5Channels.SendEvents<TreasureReceived>("ffx.interaction.treasure");

    private readonly CachedCall<FfxCall.d_MsFieldItemGet> _giveTreasure = new(() => FfxCall.MsFieldItemGet);
    private readonly InteractionSource _source = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return _giveTreasure.Hook(this, h_give_treasure);
    }

    private void Send()
    {
        // Bot: What chests and shops hold is named from FFX's tables.
        if (!FfxTables.AreLoaded) return;

        bool changed = _source.TryRead(out InteractablesRecord things, out InteractablePlacesRecord places, out InteractionRecord now);
        if (changed)
        {
            _thingsChannel.Set(things);
            _placesChannel.Set(places);
        }
        _nowChannel.Set(now);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private uint h_give_treasure(int treasure)
    {
        uint reward = _giveTreasure.Next(treasure);
        _treasureChannel.Send(new TreasureReceived(Treasures.Read(treasure), _source.IsAtChest));
        return reward;
    }
}
