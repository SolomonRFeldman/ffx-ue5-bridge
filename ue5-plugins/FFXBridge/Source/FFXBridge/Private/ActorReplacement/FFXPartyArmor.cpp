#include "ActorReplacement/FFXPartyArmor.h"

namespace
{
    FQuat Axes(const FVector& StandardX, const FVector& StandardY)
    {
        return FMatrix(StandardX, StandardY, StandardX ^ StandardY, FVector::ZeroVector).ToQuat();
    }
}

TOptional<FTransform> FFXPartyArmor::FindStandardOnArmor(uint16 WearerModelId)
{
    // Bot: Measured from the dump over every battle clip: point 15 rides the left forearm joint (Kimahri's l_arm under
    // it) at a fixed offset and the standard keeps one square turn of that joint in every frame. Lulu's rides her left
    // hand's weapon joint, which the wrist bends 17 degrees off the forearm at the median.
    static const FQuat OnForearm = Axes(FVector::XAxisVector, -FVector::YAxisVector);
    static const TMap<uint16, FQuat> StandardsInJoint =
    {
        { 0x0001, OnForearm },
        { 0x0002, OnForearm },
        { 0x0003, OnForearm },
        { 0x0004, OnForearm },
        { 0x0005, OnForearm },
        { 0x0006, Axes(-FVector::ZAxisVector, -FVector::YAxisVector) },
        { 0x0007, OnForearm },
    };
    const FQuat* StandardInJoint = StandardsInJoint.Find(WearerModelId);
    return StandardInJoint ? TOptional<FTransform>(FTransform(*StandardInJoint)) : TOptional<FTransform>();
}
