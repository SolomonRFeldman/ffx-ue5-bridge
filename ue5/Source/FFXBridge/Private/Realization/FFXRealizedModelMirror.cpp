#include "Realization/FFXRealizedModelMirror.h"

#include "Misc/Parse.h"

namespace
{
    // Bot: The mod's RealizedModelMirror.StoreName and RealizedStoreKeys.LooksSuffix.
    const TCHAR* RealizedStoreName = TEXT("FFX_UE5_RealizedModels");
    const TCHAR* RealizedLooksSuffix = TEXT(".tex");
}

FFXRealizedModelMirror::FFXRealizedModelMirror()
    : Store(RealizedStoreName)
{
}

FFXRealizedModelMirror::FChanges FFXRealizedModelMirror::TakeChanges()
{
    Store.Refresh();

    FChanges Changes;
    for (const FString& Key : Store.TakeLeft())
    {
        const uint16 ModelId = static_cast<uint16>(FParse::HexNumber(*Key.Left(4)));
        if (Key.EndsWith(RealizedLooksSuffix)) Changes.Looks.Add(ModelId);
        else                                   Changes.Geometry.Add(ModelId);
    }
    return Changes;
}

FString FFXRealizedModelMirror::GeometryKey(uint16 ModelId)
{
    return FString::Printf(TEXT("%04X"), ModelId);
}

FString FFXRealizedModelMirror::LooksKey(uint16 ModelId)
{
    return GeometryKey(ModelId) + RealizedLooksSuffix;
}
