#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Transport/FFXMirrorStore.h"

struct FFFXModelSkeleton;

// Bot: The skeletons of models FFX holds, as the mod's ActorSkeletonMirror.cs mirrors them (geometry-free
// 'FXSK' v4), keyed by model id. A skeleton is mirrored once an actor of its model is enabled. Game thread only.
class FFXBRIDGE_API FFXActorSkeletonMirror
{
public:
    FFXActorSkeletonMirror();

    bool Open() { return Store.Open(); }

    enum class EResult { Found, NotMirrored, Invalid };

    // Bot: NotMirrored until the mod publishes the model's skeleton; Invalid, with Error, when it won't parse.
    EResult FindSkeleton(uint16 ModelId, FFFXModelSkeleton& Out, FString& Error);

    // Bot: Models FFX has released since the last call.
    TArray<uint16> TakeUnloaded();

private:
    FFXMirrorStore Store;
};
