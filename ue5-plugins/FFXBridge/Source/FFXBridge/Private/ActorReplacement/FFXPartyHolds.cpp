#include "ActorReplacement/FFXPartyHolds.h"

namespace
{
    FFFXPartyHold Hold(EFFXHoldStyle Style, const FVector& GripX, const FVector& GripY)
    {
        return { Style, FMatrix(GripX, GripY, GripX ^ GripY, FVector::ZeroVector).ToQuat() };
    }

    FFFXPartyHold Fist(const FVector& GripX, const FVector& GripY, const FVector& OnFfxPalm)
    {
        FFFXPartyHold Held = Hold(EFFXHoldStyle::Fist, GripX, GripY);
        Held.FistOnFfxPalm = OnFfxPalm;
        return Held;
    }
}

const FFFXPartyHold* FFXPartyHolds::Find(uint16 HolderModelId)
{
    // Bot: Measured from the dump: FFX's palm in each member's battle clips, the standard grip on it snapped to the
    // nearest square turn of the weapon joint, the same in all but spinning frames; a fist's grip is where the weapon
    // joint rests on the palm in the idle clip, which every clip holding the weapon still shares to the hundredth of a palm.
    static const TMap<uint16, FFFXPartyHold> Holds =
    {
        { 0x0001, Fist(FVector::XAxisVector,  FVector::YAxisVector, FVector(0.644, -0.010, -0.200)) },
        { 0x0002, Fist(-FVector::YAxisVector, FVector::ZAxisVector, FVector(0.880, 0.136, -0.389))  },
        { 0x0003, Fist(-FVector::YAxisVector, FVector::ZAxisVector, FVector(0.945, 0.000, -0.281))  },
        { 0x0004, Fist(FVector::XAxisVector,  FVector::YAxisVector, FVector(0.730, -0.004, -0.228)) },
        { 0x0005, Hold(EFFXHoldStyle::Palm,    -FVector::XAxisVector,   FVector::YAxisVector)  },
        { 0x0006, Hold(EFFXHoldStyle::Carried, -FVector::YAxisVector,   -FVector::XAxisVector) },
        { 0x0007, Hold(EFFXHoldStyle::Worn,    FVector::XAxisVector,    FVector::YAxisVector)  },
    };
    return Holds.Find(HolderModelId);
}
