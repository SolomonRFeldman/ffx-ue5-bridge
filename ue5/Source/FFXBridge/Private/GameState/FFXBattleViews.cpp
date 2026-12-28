#include "GameState/FFXBattleViews.h"

#include "Channels/FFXChannelSubsystem.h"

FFFXBattleViews::FFFXBattleViews(UFFXChannelSubsystem& Channels, const UFFXTableReader& Tables)
{
    Battle.Open(TEXT("battle"), Channels.ReceiveState<FFFXBattleRecord>(TEXT("ffx.battle")), [](const FFFXBattleRecord& Sent) { return Sent; });
    Combatants.Open(TEXT("combatants"), Channels.ReceiveState<FFFXCombatantsRecord>(TEXT("ffx.battle.combatants")), &FFXBattleRecords::ToCombatants);
    Choice.Open(TEXT("choice in battle"), Channels.ReceiveState<FFFXChoiceRecord>(TEXT("ffx.battle.choice")), [&Tables](const FFFXChoiceRecord& Sent)
    {
        return FChoice{ Sent.Chooser, FFXBattleRecords::ToCommands(Sent.Commands, Tables), Sent.Targets };
    });
    Rewards.Open(TEXT("battle rewards"), Channels.ReceiveState<FFFXRewardsRecord>(TEXT("ffx.battle.rewards")), [&Tables](const FFFXRewardsRecord& Sent)
    {
        return FFXBattleRecords::ToRewards(Sent, Tables);
    });
    Spells.Open(TEXT("spells"), Channels.ReceiveState<FFFXSpellCastsRecord>(TEXT("ffx.battle.spells")), [&Tables](const FFFXSpellCastsRecord& Sent)
    {
        FSpells Now;
        for (const FFFXSpellCastRecord& Cast : Sent.Casts) Now.Casts.Add(FFXBattleRecords::ToSpell(Cast, Tables));
        Now.Characters = Sent.Characters;
        return Now;
    });
    Effects.Open(TEXT("battle effects"), Channels.ReceiveState<FFFXBattleEffectsRecord>(TEXT("ffx.battle.effects")), [&Tables](const FFFXBattleEffectsRecord& Sent)
    {
        FEffects Now;
        for (const FFFXBattleEffectRecord& Effect : Sent.Effects) Now.Playing.Add(FFXBattleRecords::ToEffect(Effect, Tables));
        Now.Characters = Sent.Characters;
        return Now;
    });
}

const FFFXEffectCharacterRecord* FFFXBattleViews::FindEffectCharacter(int32 Number) const
{
    const auto IsWanted = [Number](const FFFXEffectCharacterRecord& Each) { return Each.Participant.Chr == Number; };
    const FFFXEffectCharacterRecord* InSpell = Spells.Get().Characters.FindByPredicate(IsWanted);
    return InSpell ? InSpell : Effects.Get().Characters.FindByPredicate(IsWanted);
}
