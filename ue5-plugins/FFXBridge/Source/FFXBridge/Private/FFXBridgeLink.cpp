#include "FFXBridgeLink.h"

#include "FFXBridgeComponent.h"
#include "UObject/UObjectIterator.h"

UFFXBridgeComponent* FFXBridgeLink::Get(const UWorld* World)
{
    if (UFFXBridgeComponent* Cached = Bridge.Get()) return Cached;

    for (TObjectIterator<UFFXBridgeComponent> It; It; ++It)
    {
        if (It->GetWorld() != World) continue;

        Bridge = *It;
        return *It;
    }
    return nullptr;
}

bool FFXBridgeLink::IsFrameFresh(const UWorld* World)
{
    const UFFXBridgeComponent* Found = Get(World);
    return Found && Found->IsFrameFresh();
}
