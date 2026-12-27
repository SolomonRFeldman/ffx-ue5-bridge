#pragma once

#include "Channels/FFXStoreFollower.h"

class UFFXChannelSubsystem;
struct FFFXModelSkeleton;

// Bot: The store ffx.skeletons, from the mod's ActorSkeletonMirror.cs: the skeletons of models FFX holds, by model id. One
// comes once an actor of its model is enabled. Game thread only.
class FFXActorSkeletonMirror
{
public:
    enum class EResult { Found, NotMirrored, Invalid };

    // Bot: NotMirrored until the mod publishes the model's skeleton; Invalid, with Error, when it won't parse.
    static EResult FindSkeleton(UFFXChannelSubsystem& Channels, uint16 ModelId, FFFXModelSkeleton& Out, FString& Error);

    // Bot: Models FFX has released since the last call.
    TArray<uint16> TakeUnloaded(UFFXChannelSubsystem& Channels);

private:
    static const TCHAR* const StoreName;

    FFFXStoreFollower Store{ StoreName };
};
