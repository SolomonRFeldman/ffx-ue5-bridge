#include "GameState/FFXBattleListeners.h"

#include "Engine/World.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleListeners)

UFFXHitListener* UFFXHitListener::ListenForHits(AActor* StandIn) { return Make<UFFXHitListener>(StandIn); }

void UFFXHitListener::Listen(UWorld& World, AActor& Heard)
{
    World.GetSubsystem<UFFXBattleSubsystem>()->OnHit(&Heard).AddUObject(this, &UFFXHitListener::Tell);
}

void UFFXHitListener::Tell(const FFFXHit& Hit) { OnHit.Broadcast(Hit); }

UFFXTurnListener* UFFXTurnListener::ListenForTurns(AActor* StandIn) { return Make<UFFXTurnListener>(StandIn); }

void UFFXTurnListener::Listen(UWorld& World, AActor& Heard)
{
    World.GetSubsystem<UFFXBattleSubsystem>()->OnTurnStarted(&Heard).AddUObject(this, &UFFXTurnListener::Tell);
}

void UFFXTurnListener::Tell(const FFFXCombatant& Combatant) { OnTurnStarted.Broadcast(Combatant); }

UFFXHpListener* UFFXHpListener::ListenForHpChanges(AActor* StandIn) { return Make<UFFXHpListener>(StandIn); }

void UFFXHpListener::Listen(UWorld& World, AActor& Heard)
{
    World.GetSubsystem<UFFXBattleSubsystem>()->OnHpChanged(&Heard).AddUObject(this, &UFFXHpListener::Tell);
}

void UFFXHpListener::Tell(const FFFXCombatant& Combatant, int32 PreviousHp) { OnHpChanged.Broadcast(Combatant, PreviousHp); }

UFFXDefeatListener* UFFXDefeatListener::ListenForDefeat(AActor* StandIn) { return Make<UFFXDefeatListener>(StandIn); }

void UFFXDefeatListener::Listen(UWorld& World, AActor& Heard)
{
    World.GetSubsystem<UFFXBattleSubsystem>()->OnDefeated(&Heard).AddUObject(this, &UFFXDefeatListener::Tell);
}

void UFFXDefeatListener::Tell(const FFFXCombatant& Combatant) { OnDefeated.Broadcast(Combatant); }
