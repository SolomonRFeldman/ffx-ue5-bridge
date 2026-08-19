#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class FFXLevelExtractClient;

// Bot: A level editor toolbar button that imports the currently open room's proxies. The client
// reference must outlive the registration; the module owns both.
namespace FFXLevelProxyToolbar
{
    void Register(FFXLevelExtractClient& Client);
    void Unregister();
}

#endif
