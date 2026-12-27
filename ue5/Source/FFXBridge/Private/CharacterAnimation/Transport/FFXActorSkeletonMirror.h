#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"

class UFFXChannelSubsystem;
struct FFFXModelFile;
struct FFFXModelSkeleton;

// Bot: The store ffx.skeletons, from the mod's ActorSkeletonMirror.cs: the skeletons of models FFX holds, by model id. One
// comes once an actor of its model is enabled. Game thread only.
class FFXActorSkeletonMirror
{
public:
    explicit FFXActorSkeletonMirror(UFFXChannelSubsystem& Channels);
    ~FFXActorSkeletonMirror();

    enum class EResult { Found, NotMirrored, Invalid };

    // Bot: NotMirrored until the mod publishes the model's skeleton; Invalid, with Error, when it won't parse.
    EResult FindSkeleton(uint16 ModelId, FFFXModelSkeleton& Out, FString& Error) const;

    // Bot: Models whose skeleton FFX sent, replaced or released since the last call.
    TSet<uint16> TakeChanged() { return MoveTemp(Changed); }

private:
    void MarkChanged(const FString& Key);

    TFFXStoreReceiver<FFFXModelFile> Store;
    TSet<uint16> Changed;
    FDelegateHandle Subscription;
};
