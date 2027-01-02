using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads the abilities and overdrive modes each character has learned. Whether they know a command is told as MsGetSaveCommand
// does: by a map for each, and one map they share for the overdrives and the aeons' own.
internal sealed unsafe class AbilitySource
{
    private const int FirstOfEach   = 0x3000;
    private const int FirstOfShared = 0x3060;

    private readonly MemoryWatch _watch = new();
    private List<ListedAbility>? _listed;

    // Bot: Null when they are as they were last read.
    public AbilitiesRecord? ReadChanged()
    {
        SaveData* save = Globals.save_data;
        ReadOnlySpan<byte> shared = MemoryMarshal.AsBytes(new ReadOnlySpan<LimitAbilityMap>(&save->ability_map_limit, 1));
        if (!_watch.HasChanged(Learned(save, shared))) return null;

        _listed ??= AbilityTable.Read();
        var characters = new LearnedRecord[PartySource.Characters];
        for (int id = 0; id < characters.Length; id++)
        {
            ref PlySave saved = ref save->ply_saves[id];
            List<int> abilities = [];
            foreach (ListedAbility ability in _listed.Where(ability => ability.IsFor(id)))
                if (Knows(MapOf(ref saved), shared, ability.Command)) abilities.Add(ability.Command);
            characters[id] = new LearnedRecord(id, abilities, FfxTerms.Flagged<FfxOverdriveMode>((uint)saved.obtained_limit_modes));
        }
        return new AbilitiesRecord(characters);
    }

    private static byte[] Learned(SaveData* save, ReadOnlySpan<byte> shared)
    {
        List<byte> learned = [.. shared];
        for (int id = 0; id < PartySource.Characters; id++)
        {
            ref PlySave saved = ref save->ply_saves[id];
            learned.AddRange(MapOf(ref saved));
            learned.AddRange(BitConverter.GetBytes((uint)saved.obtained_limit_modes));
        }
        return [.. learned];
    }

    private static ReadOnlySpan<byte> MapOf(ref PlySave saved) => MemoryMarshal.AsBytes(MemoryMarshal.CreateReadOnlySpan(ref saved.abi_map, 1));

    private static bool Knows(ReadOnlySpan<byte> own, ReadOnlySpan<byte> shared, int command) =>
        command < FirstOfShared ? IsSet(own, command - FirstOfEach) : IsSet(shared, command - FirstOfShared);

    private static bool IsSet(ReadOnlySpan<byte> map, int bit) => (map[bit >> 3] >> (bit & 7) & 1) != 0;
}
