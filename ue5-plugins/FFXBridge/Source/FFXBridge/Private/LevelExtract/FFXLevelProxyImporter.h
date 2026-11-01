#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

struct FFXLevelPayload;

// Bot: Spawns a payload as transient editor proxies: one actor per PMeshInstance, labelled by shape
// name and tagged (FFXProxy, level name, shape name), and one marker per field effect entry, tagged
// as FFXFieldEffectProxyTags describes - the click surface for authoring ReplacementMap entries.
// Never saved; re-importing a cluster replaces its previous proxies.
namespace FFXLevelProxyImporter
{
    struct FSpawnCounts
    {
        int32 Shapes = 0;
        int32 FieldEffects = 0;
    };

    FSpawnCounts Spawn(UWorld* World, const FFXLevelPayload& Payload);
}

#endif
