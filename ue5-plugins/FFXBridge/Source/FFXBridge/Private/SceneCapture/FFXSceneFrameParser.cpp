#include "SceneCapture/FFXSceneFrameParser.h"

#include "Hash/xxhash.h"

namespace
{
    constexpr uint32 kTexelsPerVertex         = FFXSceneFrameParser::TexelsPerVertex;
    constexpr uint32 kFirstVertexRow          = FFXSceneFrameParser::FirstVertexRow;
    constexpr uint32 kExpectedStride          = 32;
    constexpr uint32 kSceneFrameBytesPerTexel = 16;

    constexpr uint32 kCameraTailTexels = 13;
    constexpr uint32 kTexelsPerDraw    = 3;

    // Bot: Must match SceneDrawTableEncoder: the effect table follows the draw table, one float per
    // draw, four draws to a texel.
    constexpr uint32 kMaxDraws         = 4096;
    constexpr uint32 kEffectsPerTexel  = 4;
    constexpr uint32 kEffectTableTexel = 1 + kMaxDraws * kTexelsPerDraw;
    constexpr uint32 kEffectConstantsRow = 1;
}

bool FFXSceneFrameParser::Parse(
    const FLinearColor* Texels, uint32 PitchInTexels, uint32 Width, uint32 MaxVertices,
    uint32 CopiedRows, FFXEffectFrameStream::FFrame& OutFrame)
{
    using FFrame    = FFXEffectFrameStream::FFrame;
    using FDrawRange = FFXEffectFrameStream::FDrawRange;

    const FLinearColor& Header = Texels[0];
    const uint32 VertexCount = static_cast<uint32>(Header.R);
    const uint32 StrideBytes = static_cast<uint32>(Header.G);
    const uint32 FrameSerial = static_cast<uint32>(Header.B);
    // Bot: Clamped to the table the producer actually writes, not to the row: the side tables sit
    // past the draw table, so a torn header claiming more draws would read off the end of row 0.
    const uint32 DrawCount   = FMath::Min(static_cast<uint32>(Header.A), kMaxDraws);
    const FLinearColor* const EffectConstants = Texels + static_cast<uint64>(kEffectConstantsRow) * PitchInTexels;

    if (PitchInTexels == 0 || (VertexCount == 0 && StrideBytes == 0))
    {
        return false;
    }

    if (StrideBytes != kExpectedStride)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("FFXBridge: [scene-geo] Rejected header: stride=%u (expected %u) - mod and plugin are out of sync"),
            StrideBytes, kExpectedStride);
        return false;
    }

    if (VertexCount > MaxVertices)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("FFXBridge: [scene-geo] Rejected header: %u vertices exceeds the %u this %ux texture holds"),
            VertexCount, MaxVertices, Width);
        return false;
    }

    // Bot: The frame grew between the header copy and the full one, so the tail rows were never
    // copied. Left unread, it is picked up on the next pass.
    const uint32 RowsNeeded = kFirstVertexRow + (VertexCount * kTexelsPerVertex + Width - 1) / Width;
    if (RowsNeeded > CopiedRows)
    {
        return false;
    }

    if (FrameSerial == LastSerial)
    {
        return false;
    }

    FFrame& Target = OutFrame;

    Target.Draws.Reset(DrawCount);

    uint32 RejectedRanges = 0;
    for (uint32 d = 0; d < DrawCount; ++d)
    {
        const FLinearColor& Entry    = Texels[1 + d * kTexelsPerDraw];
        const FLinearColor& Material = Texels[1 + d * kTexelsPerDraw + 1];
        const FLinearColor& Scalars  = Texels[1 + d * kTexelsPerDraw + 2];

        FDrawRange Range;
        Range.FirstVertex = static_cast<uint32>(Entry.R);
        Range.VertexCount = static_cast<uint32>(Entry.G);
        Range.TextureId   = static_cast<int32>(Entry.B);

        // Flags: bits 3-9 main shader, 10 alpha threshold present, 11-12 its scalar component.
        const uint32 Flags = static_cast<uint32>(Entry.A);
        Range.MainShader     = static_cast<EFFXMainShader>((Flags >> 3) & 0x7F);
        Range.MaterialColour = Material;
        Range.AlphaThreshold = (Flags & (1 << 10)) != 0 ? (&Scalars.R)[(Flags >> 11) & 3] : 0.0f;

        // Bot: Own table because the flags word has no room.
        const uint32 EffectBits = static_cast<uint32>(
            (&Texels[kEffectTableTexel + d / kEffectsPerTexel].R)[d % kEffectsPerTexel]);

        Range.Effect = FFXEffectDraw::FromWireBits(EffectBits, Scalars, EffectConstants + d * kTexelsPerDraw);
        // Bot: Not FromWireBits - it drops entries with no shading model, which a backdrop never has.
        Range.BlendEquation = static_cast<EFFXEffectBlend>((EffectBits >> 11) & 0x7u);

        if (Range.VertexCount == 0) continue;

        if (Range.FirstVertex + Range.VertexCount > VertexCount)
        {
            ++RejectedRanges;
            continue;
        }

        Target.Draws.Add(Range);
    }

    if (RejectedRanges > 0)
    {
        ++TornFrameCount;
        if (TornFrameCount == 1 || (TornFrameCount % 64) == 0)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("FFXBridge: [scene-geo] Discarded torn frame %u: %u of %u draw ranges point past the vertex data (%u torn total)"),
                FrameSerial, RejectedRanges, DrawCount, TornFrameCount);
        }
        return false;
    }

    LastSerial = FrameSerial;

    FXxHash64Builder HashBuilder;
    HashBuilder.Update(&VertexCount, sizeof(VertexCount));
    HashBuilder.Update(&DrawCount, sizeof(DrawCount));
    HashBuilder.Update(Texels + 1, static_cast<uint64>(DrawCount) * kTexelsPerDraw * kSceneFrameBytesPerTexel);
    HashBuilder.Update(Texels + kEffectTableTexel,
                       static_cast<uint64>((DrawCount + kEffectsPerTexel - 1) / kEffectsPerTexel) * kSceneFrameBytesPerTexel);
    HashBuilder.Update(EffectConstants, static_cast<uint64>(DrawCount) * kTexelsPerDraw * kSceneFrameBytesPerTexel);

    uint32 TexelsRemaining = VertexCount * kTexelsPerVertex;
    for (uint32 Row = kFirstVertexRow; TexelsRemaining > 0; ++Row)
    {
        const uint32 RowTexels = FMath::Min(TexelsRemaining, Width);
        HashBuilder.Update(Texels + static_cast<uint64>(Row) * PitchInTexels,
                           static_cast<uint64>(RowTexels) * kSceneFrameBytesPerTexel);
        TexelsRemaining -= RowTexels;
    }

    const float* const CameraFloats =
        reinterpret_cast<const float*>(Texels + (Width - kCameraTailTexels + 1));
    HashBuilder.Update(CameraFloats + 12, 3 * sizeof(float));
    HashBuilder.Update(CameraFloats + 16, 17 * sizeof(float));

    const uint64 ContentHash = HashBuilder.Finalize().Hash;
    if (ContentHash == LastContentHash)
    {
        return false;
    }
    LastContentHash = ContentHash;

    const FLinearColor& CameraFlag = Texels[Width - kCameraTailTexels];
    Target.bHasCamera = CameraFlag.R == 1.0f && static_cast<uint32>(CameraFlag.G) == FrameSerial;
    if (Target.bHasCamera)
    {
        FMemory::Memcpy(Target.CameraBlock, Texels + (Width - kCameraTailTexels + 1),
                        sizeof(Target.CameraBlock));
    }

    Target.Positions.Reset(VertexCount);
    Target.UVs.Reset(VertexCount);
    Target.Colors.Reset(VertexCount);

    const auto TexelAt = [Texels, PitchInTexels, Width](uint32 TexelIndex) -> const FLinearColor*
    {
        return Texels + static_cast<uint64>(kFirstVertexRow + TexelIndex / Width) * PitchInTexels
                      + (TexelIndex % Width);
    };

    for (uint32 i = 0; i < VertexCount; ++i)
    {
        const uint32 FirstTexel = i * kTexelsPerVertex;

        const FLinearColor& A = *TexelAt(FirstTexel);
        const FLinearColor& B = *TexelAt(FirstTexel + 1);

        Target.Positions.Emplace(A.R, A.G, A.B);
        Target.UVs.Emplace(A.A, B.R);
        Target.Colors.Emplace(B.G, B.B, B.A);
    }

    return true;
}
