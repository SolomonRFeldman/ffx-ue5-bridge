using System.Linq;

using SaveData = Fahrenheit.FFX.SaveData;

namespace FfxUe5;

// Bot: Reads how many of each monster were caught. The save counts them by a number the monster arena gives each
// kind.
internal sealed unsafe class CaptureCounts
{
    // Bot: MsMonsterCapture's mark for a monster that can't be caught.
    private const ushort NotCaught = 0xFF;

    // Bot: Monster 0 and the second Gemini, which no battle has, but which carry a real monster's number.
    private const uint PlaceholderHp = 1;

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
        ILookup<int, int> idsByArenaNumber = MonsterTable.All()
            .FindAll(monster => monster.Data->monster_arena_idx != NotCaught && monster.Data->hp != PlaceholderHp)
            .ToLookup(monster => (int)monster.Data->monster_arena_idx, monster => monster.Id);

        _arenaNumbers = [.. idsByArenaNumber.Select(kind => kind.Key)];
        _counts       = [.. idsByArenaNumber.Select(kind => new CaptureRecord([.. kind], 0))];
    }
}
