#pragma once

#include "CoreMinimal.h"
#include "SceneCapture/FFXEffectFrameStream.h"

// Bot: Parses a copied-back frame of the shared texture into an FFrame: header validation, the draw
// table and its side tables. Owns the parse-side state (the last frame number, torn counts); the stream owns the D3D12
// transport.
class FFXBRIDGE_API FFXSceneFrameParser
{
public:
    // Wire-format constants the transport's row arithmetic shares.
    static constexpr uint32 TexelsPerVertex = 2;
    static constexpr uint32 FirstVertexRow  = 2;

    uint32 LastFrameId() const { return LastFrameIdParsed; }

    // Parses the readback into OutFrame. False rejects the frame (torn, stale, or out of sync)
    // and leaves OutFrame unspecified.
    bool Parse(
        const FLinearColor* Texels, uint32 PitchInTexels, uint32 Width, uint32 MaxVertices,
        uint32 CopiedRows, FFXEffectFrameStream::FFrame& OutFrame);

private:
    uint32 LastFrameIdParsed = 0;
    uint32 TornFrameCount    = 0;
};
