using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 the party after each of FFX's updates.
[FhLoad(FhGameId.FFX)]
public sealed class PartyModule : FhModule
{
    private readonly StateSender<PartyRecord>     _partyChannel     = Ue5Channels.SendState<PartyRecord>("ffx.party");
    private readonly StateSender<AbilitiesRecord> _abilitiesChannel = Ue5Channels.SendState<AbilitiesRecord>("ffx.party.abilities");
    private readonly StateSender<ModelsRecord>    _modelsChannel    = Ue5Channels.SendState<ModelsRecord>("ffx.party.models");

    private readonly AbilitySource _abilities = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        _modelsChannel.Set(MemberModels.All);

        // Bot: Whose an overdrive is comes from FFX's commands.
        if (!FfxTables.AreLoaded) return;

        _partyChannel.Set(PartySource.Read());
        if (_abilities.ReadChanged() is AbilitiesRecord abilities) _abilitiesChannel.Set(abilities);
    }
}
