#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class ULevelStreamingDynamic;

// Bot: Takes streamed levels out of the world: hides each, then unloads it once a frame has rendered without it, or at
// once when it never loaded. A level still loading or joining the world is waited out.
class FFXHiddenLevelUnloader
{
public:
    void Retire(ULevelStreamingDynamic& Level);
    void Tick();

private:
    struct FRetiringLevel
    {
        TWeakObjectPtr<ULevelStreamingDynamic> Streaming;
        uint64 HiddenFrame = 0;
    };

    TArray<FRetiringLevel> Retiring;
};
