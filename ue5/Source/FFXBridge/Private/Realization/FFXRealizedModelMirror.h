#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Transport/FFXMirrorStore.h"

// Bot: The models UE5 realizes, as the mod's RealizedModelMirror.cs mirrors them into the realized store, keyed by
// model id in hex: "4007" is the model's 'FXSK' with geometry, "4007.tex" its 'FXLK' looks (FFXRealizedLooks.h).
// Game thread only.
class FFXRealizedModelMirror
{
public:
    FFXRealizedModelMirror();

    // Bot: False until the mod has created the store.
    bool Open() { return Store.Open(); }

    struct FChanges
    {
        TSet<uint16> Geometry;
        TSet<uint16> Looks;
    };

    // Bot: Re-reads the store, returning the models whose geometry or looks the mod withdrew or republished since
    // the last call. Call before copying anything in a frame.
    FChanges TakeChanges();

    // Bot: False until the mod has published the model's geometry, or once it withdraws it.
    bool CopyGeometry(uint16 ModelId, TArray<uint8>& Out) { return Store.Copy(GeometryKey(ModelId), Out); }

    // Bot: False until the mod has published the model's looks, or once it withdraws them.
    bool CopyLooks(uint16 ModelId, TArray<uint8>& Out) { return Store.Copy(LooksKey(ModelId), Out); }

private:
    static FString GeometryKey(uint16 ModelId);
    static FString LooksKey(uint16 ModelId);

    FFXMirrorStore Store;
};
