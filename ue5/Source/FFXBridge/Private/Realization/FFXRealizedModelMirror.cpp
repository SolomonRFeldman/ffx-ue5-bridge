#include "Realization/FFXRealizedModelMirror.h"

#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Transport/FFXModelFile.h"
#include "Misc/Parse.h"
#include "Realization/FFXRealizedLooks.h"

const TCHAR* const FFXRealizedModelMirror::GeometryName = TEXT("ffx.realized-geometry");
const TCHAR* const FFXRealizedModelMirror::LooksName = TEXT("ffx.realized-looks");

namespace
{
    FString RealizedKeyOf(uint16 ModelId) { return FString::Printf(TEXT("%04X"), ModelId); }

    TSet<uint16> RealizedModelsOf(const TArray<FString>& Keys)
    {
        TSet<uint16> Models;
        for (const FString& Key : Keys) Models.Add(static_cast<uint16>(FParse::HexNumber(*Key)));
        return Models;
    }
}

FFXRealizedModelMirror::FChanges FFXRealizedModelMirror::TakeChanges(UFFXChannelSubsystem& Channels)
{
    return { RealizedModelsOf(Geometry.Follow(Channels).Left), RealizedModelsOf(Looks.Follow(Channels).Left) };
}

bool FFXRealizedModelMirror::ReadGeometry(UFFXChannelSubsystem& Channels, uint16 ModelId, FFFXModelFile& Out)
{
    return Channels.GetStored(GeometryName, RealizedKeyOf(ModelId), Out);
}

bool FFXRealizedModelMirror::ReadLooks(UFFXChannelSubsystem& Channels, uint16 ModelId, FFFXSentLooks& Out)
{
    return Channels.GetStored(LooksName, RealizedKeyOf(ModelId), Out);
}
