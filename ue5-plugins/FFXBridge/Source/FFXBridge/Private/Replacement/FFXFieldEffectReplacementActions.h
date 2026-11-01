#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: Right-click actions on field effect proxies: replace their effects everywhere they appear, or
// restore them. Definitions come from the tags the proxy importer stamps.
namespace FFXFieldEffectReplacementActions
{
    void Register();
    void Unregister();
}

#endif
