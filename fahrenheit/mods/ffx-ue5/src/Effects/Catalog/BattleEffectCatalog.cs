using System.Collections.Generic;

namespace FfxUe5;

// Bot: How the catalog knows an effect: FFX's code plays it, the model's effect data has it, a monster's battle
// script plays it by number, an encounter's script plays it on one of its monsters, a monster's script sets it as
// its hit or death, or it is the hit of a monster whose script uses attacks and sets no hit.
internal enum CatalogOrigin
{
    Engine,
    EffectData,
    Script,
    EncounterScript,
    HitOverride,
    DeathOverride,
    DefaultHit,
}

// Bot: One effect of a model's own effect data, with the monsters whose scripts play it (none for an engine role);
// a monster whose attacks land it as its hit is followed by those attacks' names.
internal sealed record CatalogEffect(BattleEffectRole Role, int EffNo, CatalogOrigin Origin, string Name, SortedSet<string> PlayedBy);

// Bot: A model whose own effect data battle effects come from: a party member's weapon look, named by FFX's
// weapon names, an aeon's model, named by its aeon, or a monster's model, named by the monsters using it.
// DrawsPerTarget holds the numbers of its effect data that draw a copy on each of their owner's targets.
internal sealed record CatalogModel(ushort ModelId, string Group, SortedSet<string> Names, List<CatalogEffect> Effects)
{
    public SortedSet<int> DrawsPerTarget { get; } = [];
}

// Bot: A number in FFX's battle common effect file, with every name the catalog knows it by.
internal sealed record CatalogCommonEffect(int EffNo, SortedSet<string> Names, bool DrawsPerTarget);

// Bot: What the mod knows statically about FFX's battle effects, for the editor's effect catalog. Unresolved lists
// what a scan found but could not read, such as a script playing a computed number.
internal sealed record BattleEffectCatalog(
    List<CatalogEffect> EveryModel,
    List<CatalogModel> Models,
    List<CatalogCommonEffect> BattleCommon,
    List<string> Unresolved);
