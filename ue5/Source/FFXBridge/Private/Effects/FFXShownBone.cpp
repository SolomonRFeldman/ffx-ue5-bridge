#include "Effects/FFXShownBone.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"

bool FFXShownBone::TryGetShift(const UFFXActor& Actor, int32 Bone, const FTransform& FfxBone, FTransform& Shift)
{
    const TArray<AActor*> Bodies = Actor.GetReplacements();
    if (Bodies.IsEmpty()) return false;

    Shift = FTransform(Bodies[0]->GetActorLocation() - Actor.GetTransform().GetLocation());

    const TSharedPtr<FFFXMotionClipLibrary> Library = Actor.GetWorld()->GetSubsystem<UFFXActorPoses>()->GetMotionLibrary(Actor.GetModelId());
    if (!Library || !Library->GetModel().Joints.IsValidIndex(Bone)) return true;

    if (FFFXPointSocket Joint; FFXPointSockets::FindPoint(Bodies, FName(Library->GetModel().Joints[Bone].Name), Joint))
    {
        // Bot: Moved but not turned: a glow faces the camera, and turning it about the bone swings it off what it is on.
        Shift = FTransform(Joint.GetWorldTransform().GetLocation() - FfxBone.GetLocation());
    }
    return true;
}
