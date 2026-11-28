#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "ActorReplacement/FFXFfxHold.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXFfxWeaponGrips.generated.h"

// Where FFX's humanoid weapon hand holds each FFX weapon model: the standard grip (FFXGripStandard) on FFX's palm, turned
// to the nearest square turn, in the weapon's own space, origin at FFX's anchor, world centimetres. Learned from the holder's battle idle
// (FFXMotionBankKey::Battle) the first time FFX's hand holds the model, whatever clip plays then, and kept for every later spawn of it,
// so the weapon sits still in the hand while FFX's clips rock it.
UCLASS()
class UFFXFfxWeaponGrips : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    // Bot: The weapon's model's grip; learned now if FFX's hand holds it this frame, else unset until it does.
    TOptional<FTransform> Find(const FFFXActorHandle& Weapon);

private:
    TOptional<FTransform> Learn(const FFFXActorHandle& Weapon);

    TMap<uint16, FTransform> GripsByModel;
    FFFXFfxHold Sampler;
    TSet<FString> ReportedFailures;
};
