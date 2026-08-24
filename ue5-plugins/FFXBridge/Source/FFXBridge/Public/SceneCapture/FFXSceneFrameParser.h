#pragma once

#include "CoreMinimal.h"
#include "SceneCapture/FFXEffectFrameStream.h"

// Bot: Parses a copied-back frame of the shared texture into an FFrame: header validation, the draw
// table and its side tables. Owns the parse-side state (serials, hashes); the stream owns the D3D12
// transport.
class FFXBRIDGE_API FFXSceneFrameParser
{
public:
    // Wire-format constants the transport's row arithmetic shares.
    static constexpr uint32 TexelsPerVertex = 2;
    static constexpr uint32 FirstVertexRow  = 1;

    uint32 LastFrameSerial() const { return LastSerial; }

    // Parses the readback into OutFrame. False rejects the frame (torn, stale, or out of sync)
    // and leaves OutFrame unspecified.
    bool Parse(
        const FLinearColor* Texels, uint32 PitchInTexels, uint32 Width, uint32 MaxVertices,
        uint32 CopiedRows, FFXEffectFrameStream::FFrame& OutFrame);

private:
    uint32 LastSerial      = 0;
    uint64 LastContentHash = 0;
    uint32 TornFrameCount  = 0;
};
