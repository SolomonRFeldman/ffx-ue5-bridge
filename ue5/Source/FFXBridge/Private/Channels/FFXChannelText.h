#pragma once

#include "CoreMinimal.h"

namespace FFXChannelText
{
    // Bot: What a channel holds, as text, from its shared memory; empty when the game of that session doesn't send it.
    FString Describe(uint32 Session, const FString& Name);
}
