using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

// Bot: Effects UE5 replaces: replaced field effects, spells and battle effects stop being captured. Every field effect
// of the loaded room, every spell playing and every live battle effect (battle common and model-owned alike) go to
// UE5, which spawns the stand-ins; spells and battle effects with the hits FFX applied for them.
internal sealed class EffectReplacement
{
    private readonly EffectOwnership _ownership;
    private readonly FieldEffectRoom _fieldEffectRoom;
    private readonly FieldEffectSuppression _fieldEffects;
    private readonly FieldEffectPlacement _fieldEffectPlacement;
    private readonly FieldEffectInstanceChannel _fieldEffectInstances;
    private readonly SpellSuppression _spells;
    private readonly SpellCastChannel _spellCasts;
    private readonly SpellCastHits _spellHits;
    private readonly InvolvedCharacters _spellCharacters = new();
    private readonly BattleEffectTracker _battleEffectTracker;
    private readonly BattleEffectSuppression _battleEffects;
    private readonly BattleEffectChannel _battleEffectChannel;
    private readonly EffectHitAttribution _hits;
    private readonly EffectDrawScope _drawScope;
    private readonly FhLogger _logger;

    private readonly List<SpellCast> _playing = new();
    private readonly List<BattleEffect> _liveBattleEffects = new();

    public EffectReplacement(FhLogger logger)
    {
        _logger               = logger;
        _battleEffectTracker  = new BattleEffectTracker(logger);
        _ownership            = new EffectOwnership(logger, _battleEffectTracker);
        _fieldEffectRoom      = new FieldEffectRoom(logger);
        _fieldEffects         = new FieldEffectSuppression();
        _fieldEffectPlacement = new FieldEffectPlacement(logger);
        _fieldEffectInstances = new FieldEffectInstanceChannel(logger);
        _spells               = new SpellSuppression();
        _spellCasts           = new SpellCastChannel(logger);
        _spellHits            = new SpellCastHits();
        _battleEffects        = new BattleEffectSuppression();
        _battleEffectChannel  = new BattleEffectChannel(logger);
        _hits                 = new EffectHitAttribution(_battleEffectTracker.Roots, _spellHits);
        _drawScope            = new EffectDrawScope(logger, _ownership, _fieldEffects, _spells, _battleEffects);

        _fieldEffectInstances.Open();
        _spellCasts.Open();
        _battleEffectChannel.Open();
    }

    // Bot: Render thread, inside a draw.
    public bool CurrentDrawSuppressed => _drawScope.CurrentDrawSuppressed;

    public void Install(FhModule owner)
    {
        _ownership.Install(owner);
        _battleEffectTracker.Install(owner);
        if (!_hits.Install(owner)) _logger.Error("[effects] hit hook failed; stand-ins hear no hits.");
        _fieldEffectPlacement.Install(owner);
        _drawScope.Install(owner);
    }

    public void ApplySuppression(SuppressionSnapshot snapshot)
    {
        _fieldEffects.SetEntries(snapshot.FieldEffectEntriesByLevel);
        _spells.Set(snapshot.SpellMagicIds);
        _battleEffects.Set(snapshot.BattleEffectKeys);
    }

    // Bot: Game thread.
    public void OnGameUpdate(string level)
    {
        _ownership.TrackUpdates = _fieldEffects.HasRules || _spells.HasRules || _battleEffects.HasRules;
        _ownership.PublishIfChanged();

        if (_fieldEffectRoom.OnGameUpdate(level))
        {
            _fieldEffects.SetRoom(_fieldEffectRoom.Level);
            _fieldEffectPlacement.Clear();
        }
        _fieldEffectInstances.Publish(_fieldEffectRoom.Level, _fieldEffectRoom.EntryCount, _fieldEffectPlacement);

        SpellCastReader.ReadPlaying(_playing, _spellHits, _spellCharacters);
        _spellCasts.Publish(_playing, _spellCharacters.ByChr);

        _battleEffectTracker.ReadLive(_liveBattleEffects);
        _battleEffectChannel.Publish(_liveBattleEffects, _battleEffectTracker.Characters);
    }
}
