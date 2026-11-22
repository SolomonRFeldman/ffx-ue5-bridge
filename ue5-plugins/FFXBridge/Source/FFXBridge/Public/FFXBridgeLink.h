#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UFFXBridgeComponent;
class UWorld;

// Bot: A world's bridge component, found on first use and kept weakly.
class FFXBRIDGE_API FFXBridgeLink
{
public:
    UFFXBridgeComponent* Get(const UWorld* World);

    // Bot: Whether the world's bridge selected a new FFX update this frame (UFFXBridgeComponent::IsFrameFresh).
    bool IsFrameFresh(const UWorld* World);

private:
    TWeakObjectPtr<UFFXBridgeComponent> Bridge;
};
