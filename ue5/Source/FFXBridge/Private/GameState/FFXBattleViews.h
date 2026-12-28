#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXBattleRecords.h"
#include "GameState/FFXStateView.h"

class UFFXChannelSubsystem;
class UFFXTableReader;

// Bot: What the battle's state channels say now, worked out for mods.
class FFFXBattleViews
{
public:
    struct FChoice
    {
        int32 Chooser = INDEX_NONE;
        TArray<FFFXCommand> Commands;
        TArray<int32> Targets;
    };

    struct FSpells
    {
        TArray<FFFXSpellCast> Casts;
        TArray<FFFXEffectCharacterRecord> Characters;
    };

    struct FEffects
    {
        TArray<FFFXBattleEffect> Playing;
        TArray<FFFXEffectCharacterRecord> Characters;
    };

    FFFXBattleViews(UFFXChannelSubsystem& Channels, const UFFXTableReader& Tables);

    // Bot: Null for one no spell or effect now involves.
    const FFFXEffectCharacterRecord* FindEffectCharacter(int32 Number) const;

    TFFXStateView<FFFXBattleRecord, FFFXBattleRecord> Battle;
    TFFXStateView<FFFXCombatantsRecord, TArray<FFFXCombatant>> Combatants;
    TFFXStateView<FFFXChoiceRecord, FChoice> Choice;
    TFFXStateView<FFFXRewardsRecord, FFFXBattleRewards> Rewards;
    TFFXStateView<FFFXSpellCastsRecord, FSpells> Spells;
    TFFXStateView<FFFXBattleEffectsRecord, FEffects> Effects;
};
