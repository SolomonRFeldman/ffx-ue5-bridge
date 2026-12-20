#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Effects/FFXModelPoint.h"
#include "FFXEffectPlacementComponent.generated.h"

// Bot: Positions this actor where FFX shows the effect it stands in for, from Begin Play on: a field effect's world
// matrix, or Anchor on the character a battle effect is drawn on or a spell stand-in was placed on. An actor a rule
// spawns without it starts at the world origin and places itself.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXEffectPlacementComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFFXEffectPlacementComponent();

    // Bot: Which of the character's model points it sits on and follows, rotated and scaled as FFX draws the model.
    // Field effects ignore it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FFX")
    EFFXModelPoint Anchor = EFFXModelPoint::BattleEffect;

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    // Bot: False for an actor no effect rule spawned, or once its effect ended.
    bool FollowEffect() const;
};
