#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;

// Bot: Supplies a local pose on GetMesh()'s skeleton, for FFFXTargetPoseWriter to put on a target mesh. Each
// consumer (an anim instance, an anim node) owns its own, since Evaluate keeps per-consumer state.
class FFXBRIDGE_API FFFXPoseSource
{
public:
    virtual ~FFFXPoseSource() = default;

    virtual const USkeletalMesh* GetMesh() const = 0;

    // Bot: Game thread, before the anim update.
    virtual void PreUpdate() = 0;

    // Bot: The anim update, on any thread.
    virtual void Update(float DeltaSeconds) = 0;

    // Bot: Any thread. False while there is no pose to give.
    virtual bool Evaluate(TArray<FTransform>& OutLocalPose) = 0;
};
