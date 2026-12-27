namespace FfxUe5;

// Bot: The channel ffx.suppression, which the plugin's UFFXSuppressionSubsystem sets: what of FFX's own UE5 leaves out.
// Spells are magic ids, battle effects BattleEffectKey rule keys.
internal readonly record struct Suppression(SuppressedShape[] Shapes, SuppressedFieldEffects[] FieldEffects, int[] Spells, int[] BattleEffects);

// Bot: A shape of a level or model, by a part of its cluster's path; every shape there when Shape is empty.
internal readonly record struct SuppressedShape(string Cluster, string Shape);

// Bot: Field effects of one room, by their fp entries.
internal readonly record struct SuppressedFieldEffects(string Level, ushort[] Entries);
