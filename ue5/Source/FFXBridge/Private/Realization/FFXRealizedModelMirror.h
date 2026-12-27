#pragma once

#include "Channels/FFXStoreFollower.h"

class UFFXChannelSubsystem;
struct FFFXModelFile;
struct FFFXSentLooks;

// Bot: The models UE5 realizes, from the mod's RealizedModelMirror.cs: the stores ffx.realized-geometry and
// ffx.realized-looks, by model id. Game thread only.
class FFXRealizedModelMirror
{
public:
    struct FChanges
    {
        TSet<uint16> Geometry;
        TSet<uint16> Looks;
    };

    // Bot: The models whose geometry or looks the mod withdrew or republished since the last call. Call before reading
    // anything in a frame.
    FChanges TakeChanges(UFFXChannelSubsystem& Channels);

    // Bot: False until the mod has published the model's geometry or looks, or once it withdraws them.
    static bool ReadGeometry(UFFXChannelSubsystem& Channels, uint16 ModelId, FFFXModelFile& Out);
    static bool ReadLooks(UFFXChannelSubsystem& Channels, uint16 ModelId, FFFXSentLooks& Out);

private:
    static const TCHAR* const GeometryName;
    static const TCHAR* const LooksName;

    FFFXStoreFollower Geometry{ GeometryName };
    FFFXStoreFollower Looks{ LooksName };
};
