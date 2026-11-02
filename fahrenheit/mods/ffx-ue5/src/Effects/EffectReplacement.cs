using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: Effects UE5 replaces: replaced field effects and spells stop being captured. Replaced field effects'
// live placement and every spell playing go to UE5, which spawns the stand-ins.
internal sealed class EffectReplacement
{
    private readonly EffectOwnership _ownership;
    private readonly FieldEffectSuppression _fieldEffects;
    private readonly FieldEffectPlacement _fieldEffectPlacement;
    private readonly FieldEffectInstanceChannel _fieldEffectInstances;
    private readonly SpellSuppression _spells;
    private readonly SpellCastChannel _spellCasts;
    private readonly EffectDrawScope _drawScope;

    private readonly List<SpellCast> _playing = new();

    public EffectReplacement(FhLogger logger)
    {
        _ownership            = new EffectOwnership(logger);
        _fieldEffects         = new FieldEffectSuppression(logger);
        _fieldEffectPlacement = new FieldEffectPlacement(logger);
        _fieldEffectInstances = new FieldEffectInstanceChannel(logger);
        _spells               = new SpellSuppression();
        _spellCasts           = new SpellCastChannel(logger);
        _drawScope            = new EffectDrawScope(logger, _ownership, _fieldEffects, _spells);

        _fieldEffectInstances.Open();
        _spellCasts.Open();
    }

    // Bot: Render thread, inside a draw.
    public bool CurrentDrawSuppressed => _drawScope.CurrentDrawSuppressed;

    public void Install(FhModule owner)
    {
        _ownership.Install(owner);
        _fieldEffectPlacement.Install(owner);
        _drawScope.Install(owner);
    }

    public void ApplySuppression(SuppressionSnapshot snapshot)
    {
        _fieldEffects.SetDefinitions(snapshot.FieldEffectDefinitions);
        _spells.SetMagicIds(snapshot.SpellMagicIds);
    }

    // Bot: Game thread.
    public void OnGameUpdate(string level)
    {
        _ownership.TrackUpdates = _fieldEffects.HasRules || _spells.HasRules;
        _ownership.PublishIfChanged();

        _fieldEffects.OnGameUpdate(level);
        _fieldEffectPlacement.Track(_fieldEffects.SuppressedEntries);
        _fieldEffectInstances.Publish(_fieldEffects.ResolvedLevel, _fieldEffects.DefinitionBySuppressedEntry, _fieldEffectPlacement);

        SpellCastReader.ReadPlaying(_playing);
        _spellCasts.Publish(_playing);
    }
}
