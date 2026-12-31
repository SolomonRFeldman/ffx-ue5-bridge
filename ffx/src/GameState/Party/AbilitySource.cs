using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads the commands and overdrive modes each character has learned, as MsGetSaveCommand does: a map for each, and one map
// they share for the overdrives, whose commands name whose they are.
internal sealed unsafe class AbilitySource
{
    private const int CommandKind    = 0x3000;
    private const int FirstOverdrive = 0x3060;

    private readonly MemoryWatch _watch = new();
    private ILookup<int, int>? _overdrivesOf;

    // Bot: Null when they are as they were last read.
    public AbilitiesRecord? ReadChanged()
    {
        SaveData* save = Globals.save_data;
        ReadOnlySpan<byte> overdrives = MemoryMarshal.AsBytes(new ReadOnlySpan<LimitAbilityMap>(&save->ability_map_limit, 1));
        if (!_watch.HasChanged(Learned(save, overdrives))) return null;

        var characters = new LearnedRecord[PartySource.Characters];
        for (int id = 0; id < characters.Length; id++)
        {
            ref PlySave saved = ref save->ply_saves[id];
            List<int> commands = SetBits(MapOf(ref saved), CommandKind);
            commands.AddRange(OverdrivesOf(id).Where(command => IsSet(save, command)));
            characters[id] = new LearnedRecord(id, commands, FfxTerms.Flagged<FfxOverdriveMode>((uint)saved.obtained_limit_modes));
        }
        return new AbilitiesRecord(characters);
    }

    private static byte[] Learned(SaveData* save, ReadOnlySpan<byte> overdrives)
    {
        List<byte> learned = [.. overdrives];
        for (int id = 0; id < PartySource.Characters; id++)
        {
            ref PlySave saved = ref save->ply_saves[id];
            learned.AddRange(MapOf(ref saved));
            learned.AddRange(BitConverter.GetBytes((uint)saved.obtained_limit_modes));
        }
        return [.. learned];
    }

    private static ReadOnlySpan<byte> MapOf(ref PlySave saved) => MemoryMarshal.AsBytes(MemoryMarshal.CreateReadOnlySpan(ref saved.abi_map, 1));

    private static bool IsSet(SaveData* save, int overdrive)
    {
        int bit = overdrive - FirstOverdrive;
        return (((byte*)&save->ability_map_limit)[bit >> 3] >> (bit & 7) & 1) != 0;
    }

    private IEnumerable<int> OverdrivesOf(int character)
    {
        _overdrivesOf ??= CommandTables.All(CommandTable.Commands)
            .Where(command => command.Id >= FirstOverdrive && command.Id < FirstOverdrive + sizeof(LimitAbilityMap) * 8)
            .ToLookup(command => (int)command.Data->user_id, command => command.Id);
        return _overdrivesOf[character];
    }

    private static List<int> SetBits(ReadOnlySpan<byte> map, int first)
    {
        List<int> set = [];
        for (int bit = 0; bit < map.Length * 8; bit++)
            if ((map[bit >> 3] >> (bit & 7) & 1) != 0) set.Add(first + bit);
        return set;
    }
}
