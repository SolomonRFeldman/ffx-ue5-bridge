#include "ActorReplacement/FFXActorClipFeed.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Engine/World.h"

FFFXActorClipFeed::FFFXActorClipFeed(UFFXActorHub& InHub, const FFFXActorHandle& InFfxActor, TSharedRef<FFFXMotionClipLibrary> Library)
    : Hub(&InHub)
    , FfxActor(InFfxActor)
    , Player(InFfxActor.Slot, MoveTemp(Library))
{
}

const FFFXActorClipPose& FFFXActorClipFeed::CurrentPose()
{
    UFFXActorHub* LiveHub = Hub.Get();
    if (LiveHub && UpdatedFrame != GFrameCounter)
    {
        UpdatedFrame = GFrameCounter;

        FFFXActorClipStart Start;
        const bool bHasStart = LiveHub->TryGetClipStart(FfxActor, Start);
        Player.Update(LiveHub->GetWorld()->GetDeltaSeconds(), static_cast<uint32>(LiveHub->GetTick()), bHasStart ? &Start : nullptr);
    }
    return Player.GetPose();
}
