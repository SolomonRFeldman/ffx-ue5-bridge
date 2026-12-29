#include "Effects/FFXEffectPlacementComponent.h"

#include "Effects/FFXEffectRegistry.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXLevelEffect.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXEffectPlacementComponent)

UFFXEffectPlacementComponent::UFFXEffectPlacementComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UFFXEffectPlacementComponent::BeginPlay()
{
    Super::BeginPlay();

    // Bot: Components begin play before their actor does, so the actor's own Begin Play already starts on the effect.
    if (!FollowEffect()) SetComponentTickEnabled(false);
}

void UFFXEffectPlacementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    FollowEffect();
}

bool UFFXEffectPlacementComponent::FollowEffect() const
{
    const UFFXEffectRegistry* Registry = GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    const FFFXEffectState* State = Registry ? Registry->GetBoundState(GetOwner()) : nullptr;
    if (!State) return false;

    const FFFXEffectContext& Context = State->Context;
    if (Context.Family == EFFXEffectFamily::LevelEffect)
    {
        if (FTransform Transform; Context.LevelEffect->TryGetTransform(Transform)) GetOwner()->SetActorTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);
        return true;
    }
    if (Context.bHasDrawnOn && Context.DrawnOn.bHasModel)
    {
        GetOwner()->SetActorTransform(FFXModelPointTransform(Context.DrawnOn, Anchor), false, nullptr, ETeleportType::TeleportPhysics);
    }
    return true;
}
