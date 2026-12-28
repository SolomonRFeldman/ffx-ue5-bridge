#include "GameState/FFXRoomRecords.h"

#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRoomRecords)

TArray<FFFXRoomExit> FFXRoomRecords::ToExits(const FFFXExitsRecord& Record)
{
    const FMatrix FieldToWorld = FFXWorldTransform::FieldPointMatrix();
    TArray<FFFXRoomExit> Exits;
    for (const FFFXExitRecord& Each : Record.Exits)
    {
        FFFXRoomExit& Exit = Exits.AddDefaulted_GetRef();
        Exit.Start = FieldToWorld.TransformPosition(Each.Start);
        Exit.End = FieldToWorld.TransformPosition(Each.End);
        Exit.bArmed = Each.bArmed;
        Exit.Destinations = Each.Destinations;
    }
    return Exits;
}
