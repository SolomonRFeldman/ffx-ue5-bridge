#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectChannel.h"
#include "Effects/FFXEffectContext.h"
#include "Effects/FFXFieldEffectInstanceChannel.h"
#include "Effects/FFXSpellCastChannel.h"

// Bot: Builds what a stand-in is told about its FFX effect from the channels' records, in UE5 world space.
namespace FFXEffectContextBuilder
{
    FFFXEffectContext BattleEffect(const FFFXBattleEffect& Effect, const TArray<FFFXBattleEffectCharacter>& Characters);
    FFFXEffectHit BattleEffectHit(const FFFXBattleEffectHitRecord& Record, const TArray<FFFXBattleEffectCharacter>& Characters);
    FFFXEffectContext Spell(const FFFXSpellCast& Cast, const FFFXBattleParticipant& PlacedOn);
    FFFXEffectContext FieldEffect(const FString& LevelName, const FFFXFieldEffectInstance& Instance);
}
