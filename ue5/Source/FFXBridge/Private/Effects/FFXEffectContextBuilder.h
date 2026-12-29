#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectChannel.h"
#include "Effects/FFXEffectContext.h"
#include "Effects/FFXSpellCastChannel.h"

class UFFXActorSubsystem;

// Bot: Builds what a stand-in is told about its FFX effect from the channels' records, in UE5 world space. A character
// a UE5 actor shows has its model points at that actor's FFX_<Point> sockets, where it has them.
namespace FFXEffectContextBuilder
{
    FFFXEffectContext BattleEffect(const FFFXBattleEffect& Effect, const TArray<FFFXBattleCharacterRecord>& Characters, const UFFXActorSubsystem& Actors);
    // Bot: A spell itself is drawn on no one; UFFXEffectRegistry gives each of its stand-ins its target as DrawnOn.
    FFFXEffectContext Spell(const FFFXSpellCast& Cast, const TArray<FFFXBattleCharacterRecord>& Characters, const UFFXActorSubsystem& Actors);
    // Bot: Characters are the channel's the hit came on.
    FFFXEffectHit Hit(const FFFXEffectHitRecord& Record, const TArray<FFFXBattleCharacterRecord>& Characters, const UFFXActorSubsystem& Actors);
    FFFXEffectContext LevelEffect(UFFXLevelEffect& Effect);

    // Bot: For the hubs' hit logs, e.g. "on chr 20: critical, hp 812, mp 0 (unset), ctb 0 (unset)".
    FString DescribeHit(const FFFXEffectHit& Hit);
}
