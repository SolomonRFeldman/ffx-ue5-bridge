#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Right-click actions on FFXProxy actors: mark the selection suppressed in the ReplacementMap,
// or remove its entries. Identities come from the tags the proxy importer stamps.
namespace FFXReplacementActions
{
    void Register();
    void Unregister();
}

#endif
