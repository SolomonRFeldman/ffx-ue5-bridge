#pragma once

#include "CoreMinimal.h"
#include "SceneCapture/FFXSceneGeometryStream.h"

// Bot: Parses a copied-back frame of the shared texture into an FFrame: header validation, the draw
// table and its side tables, per-draw content hashes, and the static-region vertex snapshot. Owns
// the parse-side state (serials, hashes, snapshot); the stream owns the D3D12 transport.
class FFXBRIDGE_API FFXSceneFrameParser
{
public:
    // Wire-format constants the transport's row arithmetic shares.
    static constexpr uint32 TexelsPerVertex = 2;
    static constexpr uint32 FirstVertexRow  = 1;

    uint32 LastFrameSerial() const { return LastSerial; }

    // Bot: Reads row 0's draw table and generation, drops the snapshot when the scene changed, and
    // reports which texture rows must be copied before Parse can read the static region. False
    // means nothing new to fetch.
    bool PlanStaticFetch(
        const FLinearColor* Texels, uint32 Width, uint32 MaxVertices,
        uint32& OutFirstRow, uint32& OutEndRow);

    // Parses the readback into OutFrame. False rejects the frame (torn, stale, or out of sync)
    // and leaves OutFrame unspecified.
    bool Parse(
        const FLinearColor* Texels, uint32 PitchInTexels, uint32 Width, uint32 MaxVertices,
        uint32 CopiedRows, FFXSceneGeometryStream::FFrame& OutFrame);

private:
    int32 StaticCount() const { return StaticVerts ? StaticVerts->Positions.Num() : 0; }

    // Bot: Never mutated once published - appends replace the snapshot, so frames on the game
    // thread read theirs untouched.
    TSharedPtr<const FFXSceneGeometryStream::FStaticVertices> StaticVerts;
    int32 StaticGeneration = -1;

    uint32 LastSerial      = 0;
    uint64 LastContentHash = 0;
    uint32 TornFrameCount  = 0;
};
