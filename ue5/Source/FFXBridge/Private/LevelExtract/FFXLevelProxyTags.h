#pragma once

#include "CoreMinimal.h"

// Bot: The tags a level proxy carries: FFXProxy, the level name, then the shape name. The proxy importer writes
// them; the replacement actions tell proxies from replacement art by the marker.
namespace FFXLevelProxyTags
{
    inline const FName Marker(TEXT("FFXProxy"));
}
