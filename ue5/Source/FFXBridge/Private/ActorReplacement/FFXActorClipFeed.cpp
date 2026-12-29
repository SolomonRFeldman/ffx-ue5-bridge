#include "ActorReplacement/FFXActorClipFeed.h"

#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

FFFXActorClipFeed::FFFXActorClipFeed(const UFFXActor& InFfxActor, TSharedRef<FFFXMotionClipLibrary> Library)
    : FfxActor(&InFfxActor)
    , Player(MoveTemp(Library))
{
}

const FFFXActorClipPose& FFFXActorClipFeed::CurrentPose()
{
    const UFFXActor* Live = FfxActor.Get();
    if (Live && UpdatedFrame != GFrameCounter)
    {
        UpdatedFrame = GFrameCounter;

        const UWorld& World = *Live->GetWorld();
        Player.Update(World.GetDeltaSeconds(), World.GetSubsystem<UFFXActorSubsystem>()->GetTick(), Live->IsPresent() ? Live->FindClip() : nullptr);
    }
    return Player.GetPose();
}
