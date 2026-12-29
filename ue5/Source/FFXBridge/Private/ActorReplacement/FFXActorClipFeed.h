#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"

class FFFXMotionClipLibrary;
class UFFXActor;

// Bot: One FFX actor's clip player, shared by every pose source on the actor. It catches up at most once a
// frame, when a source first reads it, so a mesh never shows last frame's clip whatever the tick order.
class FFFXActorClipFeed
{
public:
    FFFXActorClipFeed(const UFFXActor& InFfxActor, TSharedRef<FFFXMotionClipLibrary> Library);

    // Bot: Game thread.
    const FFFXActorClipPose& CurrentPose();

private:
    TWeakObjectPtr<const UFFXActor> FfxActor;
    FFFXActorClipPlayer Player;
    uint64 UpdatedFrame = 0;
};
