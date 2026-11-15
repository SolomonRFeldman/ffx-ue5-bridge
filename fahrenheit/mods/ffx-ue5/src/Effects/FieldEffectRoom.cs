using Fahrenheit;

namespace FfxUe5;

// Bot: The loaded room's level name and how many fp entries FFX holds for it.
internal sealed class FieldEffectRoom
{
    private readonly FhLogger _logger;

    private int _heldEntryCount = -1;
    private string _reportedPendingPath = "";

    public FieldEffectRoom(FhLogger logger)
    {
        _logger = logger;
    }

    public string Level { get; private set; } = "";

    // Bot: 0 when FFX holds more entries than it can run, which is reported.
    public int EntryCount { get; private set; }

    // Bot: Game thread; true when the room changed. The level name changes before the room's fp table is live, so
    // both are watched. Leaving a battle, the room's table is live before the level name changes back, and the
    // pending map load names it.
    public bool OnGameUpdate(string levelName)
    {
        string level = PendingLevel() ?? levelName;
        int heldEntryCount = FieldParticleTable.EntryCount;
        if (level == Level && heldEntryCount == _heldEntryCount) return false;

        Level = level;
        _heldEntryCount = heldEntryCount;
        EntryCount = heldEntryCount;
        if (heldEntryCount > FieldEffectPlacement.Capacity)
        {
            _logger.Error($"[field-effects] {level} holds {heldEntryCount} field effects, more than FFX's {FieldEffectPlacement.Capacity}; none published.");
            EntryCount = 0;
        }
        return true;
    }

    private string? PendingLevel()
    {
        string path = AsyncMapLoad.PendingPath();
        if (path.Length == 0) return null;

        string? level = AsyncMapLoad.LevelOf(path);
        if (level == null && path != _reportedPendingPath)
        {
            _reportedPendingPath = path;
            _logger.Error($"[field-effects] FFX is loading '{path}', not a map file; field effects stay named by the level name meanwhile.");
        }
        return level;
    }
}
