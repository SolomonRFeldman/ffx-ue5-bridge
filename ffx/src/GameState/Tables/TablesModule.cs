using System;
using System.Collections.Generic;
using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 FFX's fixed tables once it has loaded them, and again if it loads them anew. The characters' go again when one
// is renamed too.
[FhLoad(FhGameId.FFX)]
public sealed class TablesModule : FhModule
{
    private readonly StateSender<FfxTable<CommandRow>>     _commands      = Ue5Channels.SendState<FfxTable<CommandRow>>("ffx.tables.commands");
    private readonly StateSender<FfxTable<ItemRow>>        _items         = Ue5Channels.SendState<FfxTable<ItemRow>>("ffx.tables.items");
    private readonly StateSender<FfxTable<GearAbilityRow>> _gearAbilities = Ue5Channels.SendState<FfxTable<GearAbilityRow>>("ffx.tables.gear-abilities");
    private readonly StateSender<FfxTable<MonsterRow>>     _monsters      = Ue5Channels.SendState<FfxTable<MonsterRow>>("ffx.tables.monsters");
    private readonly StateSender<FfxTable<CharacterRow>>   _characters    = Ue5Channels.SendState<FfxTable<CharacterRow>>("ffx.tables.characters");

    private readonly StateSender<FfxTable<SphereNodeKindRow>> _sphereNodeKinds = Ue5Channels.SendState<FfxTable<SphereNodeKindRow>>("ffx.tables.sphere-node-kinds");

    private readonly CharacterTable _characterTable = new();
    private nint[] _sent = [];

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        // Bot: The names FFX gives the characters itself are blank until then.
        if (!FfxTables.AreLoaded) return;

        if (_characterTable.TryReadChanged(out List<CharacterRow> characters)) _characters.Set(new(characters));
        if (!HasNewTables()) return;

        _commands.Set(new(ActionTables.ReadCommands()));
        _items.Set(new(ActionTables.ReadItems()));
        _gearAbilities.Set(new(GearAbilityTable.Read()));
        _monsters.Set(new(MonsterTable.Read()));
        _sphereNodeKinds.Set(new(SphereNodeKindTable.Read()));
    }

    private bool HasNewTables()
    {
        nint[] tables = FfxTables.Addresses();
        if (tables.AsSpan().SequenceEqual(_sent)) return false;

        _sent = tables;
        return true;
    }
}
