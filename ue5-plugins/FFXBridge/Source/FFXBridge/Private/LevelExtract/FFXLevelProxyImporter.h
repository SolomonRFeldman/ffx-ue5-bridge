#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

struct FFXLevelPayload;

// Bot: Spawns a payload as transient editor proxies: one actor per PMeshInstance, labelled by shape
// name and tagged (FFXProxy, cluster path, shape name) - the click surface for authoring
// ReplacementMap entries. Never saved; re-importing a cluster replaces its previous proxies.
namespace FFXLevelProxyImporter
{
    int32 Spawn(UWorld* World, const FFXLevelPayload& Payload);
}

#endif
