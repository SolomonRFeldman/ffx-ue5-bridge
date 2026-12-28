using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 FFX's battle after each of its updates, and every turn, action and hit in it.
[FhLoad(FhGameId.FFX)]
public sealed class BattleModule : FhModule
{
    private readonly StateSender<BattleRecord>     _battleChannel     = Ue5Channels.SendState<BattleRecord>("ffx.battle");
    private readonly StateSender<CombatantsRecord> _combatantsChannel = Ue5Channels.SendState<CombatantsRecord>("ffx.battle.combatants");
    private readonly StateSender<ChoiceRecord>     _choiceChannel     = Ue5Channels.SendState<ChoiceRecord>("ffx.battle.choice");
    private readonly StateSender<RewardsRecord>    _rewardsChannel    = Ue5Channels.SendState<RewardsRecord>("ffx.battle.rewards");
    private readonly EventSender<TurnRecord>       _turnsChannel      = Ue5Channels.SendEvents<TurnRecord>("ffx.battle.turns");
    private readonly EventSender<ActionRecord>     _actionsChannel    = Ue5Channels.SendEvents<ActionRecord>("ffx.battle.actions");
    private readonly EventSender<HitRecord>        _hitsChannel       = Ue5Channels.SendEvents<HitRecord>("ffx.battle.hits");

    private readonly BattleTurns _turns = new();
    private BattlePhase _phase;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (!BattleHits.Install(this)) _logger.Error("[battle] a hit hook failed; UE5 misses hits");
        if (!_turns.Install(this)) _logger.Error("[battle] a turn hook failed; UE5 misses turns or actions");

        BattleHits.Applied  += hit => _hitsChannel.Send(hit);
        _turns.TurnGiven    += turn => _turnsChannel.Send(turn);
        _turns.ActionBegan  += action => _actionsChannel.Send(action);

        _rewardsChannel.Set(RewardSource.None);
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        BattleRecord battle = BattleSource.Read();
        _battleChannel.Set(battle);
        _combatantsChannel.Set(new CombatantsRecord(CombatantSource.Read()));
        _choiceChannel.Set(ChoiceSource.Read());

        if (battle.Phase == BattlePhase.Starting) _rewardsChannel.Set(RewardSource.None);
        // Bot: Once, as FFX counts them down on its screen.
        if (battle.Phase == BattlePhase.Results && _phase != BattlePhase.Results) _rewardsChannel.Set(RewardSource.Read());
        _phase = battle.Phase;
    }
}
