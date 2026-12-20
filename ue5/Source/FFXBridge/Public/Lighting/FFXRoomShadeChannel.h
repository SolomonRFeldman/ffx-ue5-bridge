#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: A walkmesh triangle with how lit FFX finds a character standing at each corner: 0.15 dark to 1 fully lit.
struct FFFXShadedTriangle
{
    FVector  FieldCorners[3];
    float    Lit[3] = { 1.0f, 1.0f, 1.0f };
};

// Bot: Reads FFX_UE5_RoomShade, the shade FFX paints on the room's walkmesh as the mod's RoomShadeChannel published
// it; no triangles when the room paints none.
class FFXRoomShadeChannel
{
public:
    // Bot: True with the room's shade when it changed since the last read.
    bool TryReadChanged(TArray<FFFXShadedTriangle>& Out);

private:
    FVector ReadVector(int32 Offset) const;

    FFXSharedMemoryChannel Channel;
    uint32 ReadSerial = 0;
};
