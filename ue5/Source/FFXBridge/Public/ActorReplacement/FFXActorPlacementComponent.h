#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "Components/ActorComponent.h"
#include "FFXActorPlacementComponent.generated.h"

class UFFXActorHub;

// Puts this actor where FFX places its FFX actor, each FFX update before anything on it ticks, and hides it while FFX
// doesn't draw it. One FFX attaches to another actor's model point (a weapon in a hand) is attached by its origin to
// the holder's stand-in at that point's FFX_<Point> socket; it offsets its own components to sit otherwise.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXActorPlacementComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Bot: Off, it stays exactly where FFX puts its FFX actor, whatever stands in for the holder: where FFX's own
    // effects on it play.
    UPROPERTY()
    bool bAttachesToStandIns = true;

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void OnFrameStart(bool bNewUpdate);
    void Apply(const UFFXActorHub& Hub, const FFFXActorPlacementState& Placement);
    bool TryAttach(const UFFXActorHub& Hub, const FFFXActorPlacementState& Placement);
    void Detach();
    void ReportMissingSocket(const AActor& Holder, FName Socket);

    FFFXActorHandle FfxActor;
    FDelegateHandle FrameStartHandle;
    TOptional<bool> LastDrawn;
    FString ReportedMissingSocket;
};
