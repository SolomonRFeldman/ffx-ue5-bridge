namespace FfxUe5;

// Bot: The channel ffx.level.effects: every fp entry of the loaded room, by its index, replaced or not.
internal readonly record struct LevelEffectsRecord(string LevelName, LevelEffectRecord[] Entries);

// Bot: WorldMatrix is FFX's own, in field space, and means something only with HasWorldMatrix. An entry bound to a bone of an actor
// names the actor's slot, -1 for none. BoneMatrix is that bone in field space as FFX last placed the entry on it, and means something
// only with HasBoneMatrix.
internal readonly record struct LevelEffectRecord(
    LevelEffectRunState RunState,
    bool                HasWorldMatrix,
    RowMatrix           WorldMatrix,
    int                 BoundToSlot,
    int                 BoundBone,
    bool                HasBoneMatrix,
    RowMatrix           BoneMatrix);
