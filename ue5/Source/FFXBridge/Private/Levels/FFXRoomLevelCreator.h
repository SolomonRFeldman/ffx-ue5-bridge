#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Makes an empty room level in a mod for the FFX room given, and opens it. It holds no lighting: the base level
// lights every room until the mod claims Lighting. An existing level of that name just opens.
namespace FFXRoomLevelCreator
{
    void CreateAndOpen(const FString& FFXLevelName, const FString& MountRoot);
}

#endif
