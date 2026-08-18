#include "SceneCapture/FFXSceneFrameParser.h"

#include "Hash/xxhash.h"

namespace
{
    constexpr uint32 kTexelsPerVertex = FFXSceneFrameParser::TexelsPerVertex;
    constexpr uint32 kFirstVertexRow  = FFXSceneFrameParser::FirstVertexRow;
    constexpr uint32 kExpectedStride  = 32;
    constexpr uint32 kBytesPerTexel   = 16;

    constexpr uint32 kCameraTailTexels = 13;
    constexpr uint32 kTexelsPerDraw    = 3;

    // Must match SceneGeometrySharedBuffer: the anim table follows the draw table, and each slot is
    // two texels of layer texture ids then eight of the captured cb0 block.
    constexpr uint32 kMaxDraws          = 4096;
    constexpr uint32 kTexelsPerAnimSlot = 10;
    constexpr uint32 kMaxAnimSlots      = 127;
    constexpr uint32 kAnimTableTexel    = 1 + kMaxDraws * kTexelsPerDraw;

    // Bot: The effect table follows the anim table: one float per draw, four draws to a texel.
    constexpr uint32 kEffectsPerTexel  = 4;
    constexpr uint32 kEffectTableTexel = kAnimTableTexel + kMaxAnimSlots * kTexelsPerAnimSlot;

    // Bot: Which PMesh segment each draw is - (mesh id << 6) | segment index - four to a texel, in
    // the same row 0 slack the effect table uses.
    constexpr uint32 kSegmentIdsPerTexel  = 4;
    constexpr uint32 kSegmentIdTableTexel = kEffectTableTexel + kMaxDraws / kEffectsPerTexel;
    constexpr int32  kSegmentIndexBits    = 6;

    // Bot: Which set of assets is loaded; changes when a map or battle load releases the previous one.
    constexpr uint32 kSceneGenerationTexel = kSegmentIdTableTexel + kMaxDraws / kSegmentIdsPerTexel;

    constexpr uint32 kBackdropDepthTexel = kSceneGenerationTexel + 1;

    // Slot layout: [id0..id3][id4,id5,-,-] then six (translate.xy, scale.xy) rects, then
    // [AlphaThreshold, layer1, layer2, layer3] and [layer4, layer5, layer6, -].
    void ReadAnimLayers(
        const FLinearColor* Texels, uint32 AnimSlot, FFXSceneGeometryStream::FDrawRange& Range)
    {
        using FDrawRange = FFXSceneGeometryStream::FDrawRange;

        const uint32 Base       = kAnimTableTexel + AnimSlot * kTexelsPerAnimSlot;
        const FLinearColor& Id0 = Texels[Base];
        const FLinearColor& Id1 = Texels[Base + 1];
        const FLinearColor& W0  = Texels[Base + 8];
        const FLinearColor& W1  = Texels[Base + 9];

        const float Ids[FDrawRange::AnimLayerCount]     = { Id0.R, Id0.G, Id0.B, Id0.A, Id1.R, Id1.G };
        const float Weights[FDrawRange::AnimLayerCount] = { W0.G, W0.B, W0.A, W1.R, W1.G, W1.B };

        for (int32 Layer = 0; Layer < FDrawRange::AnimLayerCount; ++Layer)
        {
            const FLinearColor& Rect = Texels[Base + 2 + Layer];

            FDrawRange::FAnimLayer& Out = Range.AnimLayers[Layer];
            Out.TextureId = static_cast<int32>(Ids[Layer]);
            Out.Rect      = FVector4f(Rect.R, Rect.G, Rect.B, Rect.A);
            Out.Weight    = Weights[Layer];

            Range.bHasAnimLayers |= Out.TextureId != INDEX_NONE && Out.Weight > 0.0f;
        }
    }
}

bool FFXSceneFrameParser::PlanStaticFetch(
    const FLinearColor* Texels, uint32 Width, uint32 MaxVertices,
    uint32& OutFirstRow, uint32& OutEndRow)
{
    using FFrame = FFXSceneGeometryStream::FFrame;

    const uint32 DrawCount  = FMath::Min(static_cast<uint32>(Texels[0].A), kMaxDraws);
    const int32  Generation = static_cast<int32>(Texels[kSceneGenerationTexel].R);

    uint32 StaticEnd = 0;
    for (uint32 d = 0; d < DrawCount; ++d)
    {
        const FLinearColor& Entry = Texels[1 + d * kTexelsPerDraw];
        const uint32 First = static_cast<uint32>(Entry.R);
        const uint32 Count = static_cast<uint32>(Entry.G);

        if (First >= static_cast<uint32>(FFrame::StaticVertexBase))
        {
            StaticEnd = FMath::Max(StaticEnd, First + Count);
        }
    }

    if (Generation != StaticGeneration)
    {
        StaticVerts.Reset();
        StaticGeneration = Generation;
    }

    const uint32 FirstVertex = static_cast<uint32>(FFrame::StaticVertexBase + StaticCount());
    const uint32 LastVertex  = FMath::Min(StaticEnd, MaxVertices);
    if (LastVertex <= FirstVertex)
    {
        return false;
    }

    // Bot: The vertex the read stopped at may sit mid-row, so its row is copied again; the source
    // never changes once written, which is what makes that free.
    OutFirstRow = kFirstVertexRow + (FirstVertex * kTexelsPerVertex) / Width;
    OutEndRow   = kFirstVertexRow + (LastVertex * kTexelsPerVertex - 1) / Width + 1;
    return true;
}

bool FFXSceneFrameParser::Parse(
    const FLinearColor* Texels, uint32 PitchInTexels, uint32 Width, uint32 MaxVertices,
    uint32 CopiedRows, FFXSceneGeometryStream::FFrame& OutFrame)
{
    using FFrame    = FFXSceneGeometryStream::FFrame;
    using FDrawRange = FFXSceneGeometryStream::FDrawRange;

    const FLinearColor& Header = Texels[0];
    const uint32 VertexCount = static_cast<uint32>(Header.R);
    const uint32 StrideBytes = static_cast<uint32>(Header.G);
    const uint32 FrameSerial = static_cast<uint32>(Header.B);
    // Bot: Clamped to the table the producer actually writes, not to the row: the side tables sit
    // past the draw table, so a torn header claiming more draws would read off the end of row 0.
    const uint32 DrawCount   = FMath::Min(static_cast<uint32>(Header.A), kMaxDraws);
    const int32  SceneGeneration = static_cast<int32>(Texels[kSceneGenerationTexel].R);

    // Bot: A settled frame legitimately carries zero vertices of its own - its draws point into the
    // static region and the camera still rides the tail. Only a never-written header is silent.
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
    Target.SceneGeneration = SceneGeneration;

    const FLinearColor& BackdropTexel = Texels[kBackdropDepthTexel];
    Target.BackdropDepth.A = BackdropTexel.R;
    Target.BackdropDepth.B = BackdropTexel.G;
    Target.BackdropDepth.bHasValues = BackdropTexel.B != 0.0f;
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

        // Flags: bits 0-1 blend mode, bit 2 has vertex color, bits 3-9 main shader.
        const uint32 Flags = static_cast<uint32>(Entry.A);
        const uint32 BlendBits = Flags & 0x3;
        Range.BlendMode = BlendBits == 2 ? FDrawRange::EBlendMode::Translucent
                        : BlendBits == 1 ? FDrawRange::EBlendMode::AlphaTested
                        : FDrawRange::EBlendMode::Opaque;
        Range.bHasVertexColor = (Flags & 0x4) != 0;
        Range.MainShader     = static_cast<EFFXMainShader>((Flags >> 3) & 0x7F);
        Range.MaterialColour = Material;
        Range.bAlphaBlending = (Flags & (1 << 13)) != 0;
        Range.bStaticGeometry = (Flags & (1 << 14)) != 0;
        Range.bDoubleSided   = (Flags & (1 << 15)) != 0;
        Range.AlphaThreshold = (Flags & (1 << 10)) != 0 ? (&Scalars.R)[(Flags >> 11) & 3] : 0.0f;

        // The permutation's own discard, and the faithful cutout-vs-blended signal.
        Range.bDiscards = (Flags & (1 << 23)) != 0;

        // Flags bits 16-22 hold the anim slot plus one; 0 means the draw has no layers.
        const uint32 AnimSlot = (Flags >> 16) & 0x7F;
        if (AnimSlot != 0)
        {
            ReadAnimLayers(Texels, AnimSlot - 1, Range);
        }

        // Bot: Own table because the flags word is full to bit 23.
        const uint32 EffectBits = static_cast<uint32>(
            (&Texels[kEffectTableTexel + d / kEffectsPerTexel].R)[d % kEffectsPerTexel]);

        Range.Effect = FFXEffectDraw::FromWireBits(EffectBits, Scalars);

        // Bot: Not FromWireBits - it drops entries with no shading model, which a backdrop never has.
        Range.BlendEquation = static_cast<EFFXEffectBlend>((EffectBits >> 11) & 0x7u);

        Range.SegmentId = static_cast<int32>(
            (&Texels[kSegmentIdTableTexel + d / kSegmentIdsPerTexel].R)[d % kSegmentIdsPerTexel]);
        Range.MeshId = Range.SegmentId >> kSegmentIndexBits;

        if (Range.VertexCount == 0) continue;

        // Bot: Static draws point past the frame's own vertices; their bound is checked after the
        // static region has been read.
        const bool bStaticRange = Range.FirstVertex >= static_cast<uint32>(FFrame::StaticVertexBase);

        if (!bStaticRange && Range.FirstVertex + Range.VertexCount > VertexCount)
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
    HashBuilder.Update(Texels + 1, static_cast<uint64>(DrawCount) * kBytesPerTexel);

    uint32 TexelsRemaining = VertexCount * kTexelsPerVertex;
    for (uint32 Row = kFirstVertexRow; TexelsRemaining > 0; ++Row)
    {
        const uint32 RowTexels = FMath::Min(TexelsRemaining, Width);
        HashBuilder.Update(Texels + static_cast<uint64>(Row) * PitchInTexels,
                           static_cast<uint64>(RowTexels) * kBytesPerTexel);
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

    for (FDrawRange& Range : Target.Draws)
    {
        // Bot: Static geometry is never rewritten, so its region offset is the identity - skipping
        // the hash walk over most of the scene's vertices is the point.
        if (Range.bStaticGeometry)
        {
            Range.ContentHash = Range.FirstVertex;
            continue;
        }

        FXxHash64Builder DrawHash;
        DrawHash.Update(&Range.TextureId, sizeof(Range.TextureId));
        const uint8 BlendByte = static_cast<uint8>(Range.BlendMode);
        DrawHash.Update(&BlendByte, sizeof(BlendByte));

        const uint32 TexelBBytes = Range.bHasVertexColor ? kBytesPerTexel : sizeof(float);

        for (uint32 v = 0; v < Range.VertexCount; ++v)
        {
            const uint32 FirstTexel = (Range.FirstVertex + v) * kTexelsPerVertex;

            DrawHash.Update(TexelAt(FirstTexel), kBytesPerTexel);
            DrawHash.Update(&TexelAt(FirstTexel + 1)->R, TexelBBytes);
        }

        Range.ContentHash = DrawHash.Finalize().Hash;
    }

    // Bot: Appends build a fresh snapshot: frames already holding the old one keep reading it
    // untouched.
    {
        uint32 StaticEnd = 0;
        for (const FDrawRange& Range : Target.Draws)
        {
            if (Range.FirstVertex >= static_cast<uint32>(FFrame::StaticVertexBase))
            {
                StaticEnd = FMath::Max(StaticEnd, Range.FirstVertex + Range.VertexCount);
            }
        }
        StaticEnd = FMath::Min(StaticEnd, MaxVertices);

        const uint32 AlreadyRead =
            static_cast<uint32>(FFrame::StaticVertexBase) + StaticCount();

        if (StaticEnd > AlreadyRead)
        {
            TSharedPtr<FFXSceneGeometryStream::FStaticVertices> Grown =
                StaticVerts
                    ? MakeShared<FFXSceneGeometryStream::FStaticVertices>(*StaticVerts)
                    : MakeShared<FFXSceneGeometryStream::FStaticVertices>();

            for (uint32 i = AlreadyRead; i < StaticEnd; ++i)
            {
                const uint32 FirstTexel = i * kTexelsPerVertex;

                const FLinearColor& A = *TexelAt(FirstTexel);
                const FLinearColor& B = *TexelAt(FirstTexel + 1);

                Grown->Positions.Emplace(A.R, A.G, A.B);
                Grown->UVs.Emplace(A.A, B.R);
                Grown->Colors.Emplace(B.G, B.B, B.A);
            }

            StaticVerts = Grown;
        }
    }

    Target.Static = StaticVerts;

    // Bot: A static draw whose vertices have not arrived yet drops alone; the frame is still good.
    const uint32 StaticLimit = static_cast<uint32>(FFrame::StaticVertexBase + StaticCount());
    Target.Draws.RemoveAll([StaticLimit](const FDrawRange& Range)
    {
        return Range.FirstVertex >= static_cast<uint32>(FFrame::StaticVertexBase)
            && Range.FirstVertex + Range.VertexCount > StaticLimit;
    });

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
