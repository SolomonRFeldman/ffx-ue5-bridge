using System.Collections.Generic;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads how many of each monster were caught. The save counts them by a number the monster arena gives each.
internal sealed unsafe class CaptureCounts
{
    // Bot: MsMonsterCapture's mark for a monster that can't be caught.
    private const ushort NotCaught = 0xFF;

    private int[]? _arenaNumbers;
    private CaptureRecord[] _counts = [];

    // Bot: Empty until FFX has loaded its monsters.
    public CaptureRecord[] Read(SaveData* save)
    {
        if (_arenaNumbers is null && FfxTables.AreLoaded) FindMonsters();
        if (_arenaNumbers is null) return _counts;

        for (int i = 0; i < _counts.Length; i++)
            _counts[i] = _counts[i] with { Count = save->monsters_captured[_arenaNumbers[i]] };
        return _counts;
    }

    private void FindMonsters()
    {
        List<LoadedMonster> monsters = MonsterTable.All().FindAll(monster => monster.Data->monster_arena_idx != NotCaught);
        _arenaNumbers = [.. monsters.ConvertAll(monster => (int)monster.Data->monster_arena_idx)];
        _counts       = [.. monsters.ConvertAll(monster => new CaptureRecord(monster.Id, 0))];
    }
}
