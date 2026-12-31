#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectContext.h"

class UFFXActorSubsystem;
class UFFXBattleEffect;
class UFFXBattleSubsystem;
struct FFFXEffectCharacterRecord;
struct FFFXHitRecord;
struct FFFXSpellCastRecord;

// Bot: Builds what a stand-in is told about its FFX effect, in UE5 world space. A character a UE5 actor shows has its model points
// at that actor's FFX_<Point> sockets, where it has them.
namespace FFXEffectContextBuilder
{
    FFFXEffectContext BattleEffect(const UFFXBattleEffect& Playing, const UFFXBattleSubsystem& Battle);
    // Bot: A spell itself is drawn on no one; UFFXEffectRegistry gives each of its stand-ins its target as DrawnOn.
    FFFXEffectContext Spell(const FFFXSpellCastRecord& Cast, const UFFXBattleSubsystem& Battle);
    FFFXEffectHit Hit(const FFFXHitRecord& Hit, const UFFXBattleSubsystem& Battle);
    FFFXEffectContext LevelEffect(UFFXLevelEffect& Effect);

    FFFXEffectCharacter Character(const FFFXEffectCharacterRecord& Record, const UFFXActorSubsystem& Actors);

    // Bot: For the spawners' hit logs, e.g. "on chr 20: critical, hp 812, mp 0 (unset), ctb 0 (unset)".
    FString DescribeHit(const FFFXEffectHit& Hit);
}
