#include "Effects/FFXEffectStateComponent.h"

#include "Effects/FFXEffectRegistry.h"
#include "Engine/World.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXEffectStateComponent)

UFFXEffectStateComponent::UFFXEffectStateComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UFFXEffectStateComponent::BeginPlay()
{
    Super::BeginPlay();

    const UFFXEffectRegistry* Registry = GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    if (!Registry || !Registry->GetBoundEffect(GetOwner()).IsSet()) SetComponentTickEnabled(false);
}

bool UFFXEffectStateComponent::GetEffect(FFFXEffectContext& Context) const
{
    const UFFXEffectRegistry* Registry = GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    const FFFXEffectState* State = bStarted && Registry ? Registry->GetBoundState(GetOwner()) : nullptr;
    if (!State) return false;

    Context = State->Context;
    return true;
}

void UFFXEffectStateComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    const FFFXEffectState* State = GetWorld()->GetSubsystem<UFFXEffectRegistry>()->GetBoundState(GetOwner());
    if (!State) return;

    if (bStarted) OnUpdated.Broadcast(State->Context);
    else          OnStarted.Broadcast(State->Context);
    bStarted = true;

    for (; HitsHeard < State->Hits.Num(); ++HitsHeard) OnHit.Broadcast(State->Context, State->Hits[HitsHeard]);
}
