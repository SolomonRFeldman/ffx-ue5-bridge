#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Right-click actions on FFX proxies and the actors replacing them: claim the selection's FFX shapes,
// or release them. Identities come from the tags the proxy importer stamps.
namespace FFXRoomReplacementActions
{
    void Register();
    void Unregister();
}

#endif
