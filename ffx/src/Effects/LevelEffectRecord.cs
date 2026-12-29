namespace FfxUe5;

// Bot: The channel ffx.level.effects: every fp entry of the loaded room, by its index, replaced or not.
internal readonly record struct LevelEffectsRecord(string LevelName, LevelEffectRecord[] Entries);

// Bot: WorldMatrix is FFX's own, in field space, and means something only with HasWorldMatrix. An entry bound to a bone of an actor
// names the actor's slot, -1 for none.
internal readonly record struct LevelEffectRecord(
    LevelEffectRunState RunState,
    bool                HasWorldMatrix,
    RowMatrix           WorldMatrix,
    int                 BoundToSlot,
    int                 BoundBone);
