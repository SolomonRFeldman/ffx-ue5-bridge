#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "Components/ActorComponent.h"
#include "FFXActorPlacementComponent.generated.h"

class UFFXActorHub;

// Puts this actor where FFX places its FFX actor, each FFX update before anything on it ticks, and hides it while FFX
// doesn't draw it. One FFX attaches to another actor's model point (a weapon in a hand) is attached by its
// FFX_AttachPoint socket (else its origin) to the holder's stand-in at that point's FFX_<Point> socket.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXActorPlacementComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // Bot: Where the attach point sits off the holder's point while attached, in the point's frame, in world
    // centimetres: how the hand holding it holds it this frame. Identity lays it on the point.
    void SetHeldOffset(const FTransform& Offset);

private:
    void OnFrameStart(bool bNewUpdate);
    void Apply(const UFFXActorHub& Hub, const FFFXActorPlacementState& Placement);
    bool TryAttach(const UFFXActorHub& Hub, const FFFXActorPlacementState& Placement);
    void PlaceOnPoint();
    void Detach();
    void ReportMissingSocket(const AActor& Holder, FName Socket);

    FTransform HeldOffset;
    // Bot: The actor's scale in the point's units, at FFX's scale; unset while it isn't attached.
    TOptional<FVector> ScaleOnPoint;
    FFFXActorHandle FfxActor;
    FDelegateHandle FrameStartHandle;
    TOptional<bool> LastDrawn;
    FString ReportedMissingSocket;
};
