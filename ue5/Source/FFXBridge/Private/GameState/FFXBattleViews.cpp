#include "GameState/FFXBattleViews.h"

#include "Channels/FFXChannelSubsystem.h"

namespace
{
    template <typename T>
    T AsSent(const T& Sent) { return Sent; }
}

FFFXBattleViews::FFFXBattleViews(UFFXChannelSubsystem& Channels, const UFFXTableReader& Tables)
{
    Battle.Open(TEXT("battle"), Channels.ReceiveState<FFFXBattleRecord>(TEXT("ffx.battle")), &AsSent<FFFXBattleRecord>);
    Combatants.Open(TEXT("combatants"), Channels.ReceiveState<FFFXCombatantsRecord>(TEXT("ffx.battle.combatants")), &AsSent<FFFXCombatantsRecord>);
    Choice.Open(TEXT("choice in battle"), Channels.ReceiveState<FFFXChoiceRecord>(TEXT("ffx.battle.choice")), [&Tables](const FFFXChoiceRecord& Sent)
    {
        return FChoice{ Sent.Chooser, FFXBattleRecords::ToCommands(Sent.Commands, Tables), Sent.Targets };
    });
    Rewards.Open(TEXT("battle rewards"), Channels.ReceiveState<FFFXRewardsRecord>(TEXT("ffx.battle.rewards")), [&Tables](const FFFXRewardsRecord& Sent)
    {
        return FFXBattleRecords::ToRewards(Sent, Tables);
    });
    Spells.Open(TEXT("spells"), Channels.ReceiveState<FFFXSpellCastsRecord>(TEXT("ffx.battle.spells")), &AsSent<FFFXSpellCastsRecord>);
    Effects.Open(TEXT("battle effects"), Channels.ReceiveState<FFFXBattleEffectsRecord>(TEXT("ffx.battle.effects")), &AsSent<FFFXBattleEffectsRecord>);
}

const FFFXEffectCharacterRecord* FFFXBattleViews::FindEffectCharacter(int32 Number) const
{
    const auto IsWanted = [Number](const FFFXEffectCharacterRecord& Each) { return Each.Participant.Chr == Number; };
    const FFFXEffectCharacterRecord* InSpell = Spells.Get().Characters.FindByPredicate(IsWanted);
    return InSpell ? InSpell : Effects.Get().Characters.FindByPredicate(IsWanted);
}
