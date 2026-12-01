#include "ActorReplacement/FFXActorClipFeed.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Engine/World.h"

FFFXActorClipFeed::FFFXActorClipFeed(UFFXActorHub& InHub, const FFFXActorHandle& InFfxActor, TSharedRef<FFFXMotionClipLibrary> Library)
    : Hub(&InHub)
    , FfxActor(InFfxActor)
    , Player(MoveTemp(Library))
{
}

const FFFXActorClipPose& FFFXActorClipFeed::CurrentPose()
{
    UFFXActorHub* LiveHub = Hub.Get();
    if (LiveHub && UpdatedFrame != GFrameCounter)
    {
        UpdatedFrame = GFrameCounter;

        FFFXActorClipRecord Clip;
        const bool bHasClip = LiveHub->TryGetClip(FfxActor, Clip);
        Player.Update(LiveHub->GetWorld()->GetDeltaSeconds(), static_cast<uint32>(LiveHub->GetTick()), bHasClip ? &Clip : nullptr);
    }
    return Player.GetPose();
}
