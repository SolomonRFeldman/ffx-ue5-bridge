#include "SceneCapture/FFXSceneGeometryStream.h"

#include "Async/Async.h"
#include "Hash/xxhash.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"
#include "Misc/ScopeLock.h"

#include <atomic>

#if PLATFORM_WINDOWS
#include "ID3D12DynamicRHI.h"
#include "d3d12.h"
#endif

namespace
{
    constexpr uint32 kTexelsPerVertex = 2;
    constexpr uint32 kFirstVertexRow  = 1;
    constexpr uint32 kExpectedStride  = 32;
    constexpr uint32 kBytesPerTexel   = 16;

    constexpr double kHeaderPollSeconds = 0.003;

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

const TCHAR* FFXSceneGeometryStream::DefaultSharedName()
{
    return TEXT("FFX_GPU_SceneGeometry");
}

struct FFXSceneGeometryStream::FImpl
{
#if PLATFORM_WINDOWS
    TRefCountPtr<ID3D12Resource>            SharedTexture;
    TRefCountPtr<ID3D12CommandQueue>        CopyQueue;
    TRefCountPtr<ID3D12CommandAllocator>    CopyAllocator;
    TRefCountPtr<ID3D12GraphicsCommandList> CopyList;
    TRefCountPtr<ID3D12Fence>               CopyFence;
    TRefCountPtr<ID3D12Resource>            ReadbackBuffer;
    HANDLE FenceEvent = nullptr;
    uint64 FenceValue = 0;

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT ReadbackFootprint = {};

    uint32 TextureWidth  = 0;
    uint32 TextureHeight = 0;
    uint32 MaxVertices   = 0;

    uint32 CopiedRows      = 0;
    uint32 LastFrameSerial = 0;
    uint64 LastContentHash = 0;
    uint32 TornFrameCount = 0;
    bool bConnected = false;
    FFrame ParseFrame;

    bool bReaderStarted = false;

    std::atomic<bool> bStopRequested{ false };
    std::atomic<bool> bConnectFailed{ false };
    TFuture<void> ReaderThread;

    FCriticalSection FrameLock;
    FFrame SharedFrame;
    bool bSharedFrameValid = false;

    void ReleaseAll()
    {
        ReadbackBuffer.SafeRelease();
        CopyFence.SafeRelease();
        CopyList.SafeRelease();
        CopyAllocator.SafeRelease();
        CopyQueue.SafeRelease();
        SharedTexture.SafeRelease();
        if (FenceEvent)
        {
            CloseHandle(FenceEvent);
            FenceEvent = nullptr;
        }
    }

    void InterruptibleSleep(double Seconds)
    {
        const double Until = FPlatformTime::Seconds() + Seconds;
        while (!bStopRequested.load() && FPlatformTime::Seconds() < Until)
        {
            FPlatformProcess::Sleep(0.002f);
        }
    }

    void WaitCopyFence()
    {
        if (CopyFence->GetCompletedValue() < FenceValue)
        {
            CopyFence->SetEventOnCompletion(FenceValue, FenceEvent);
            WaitForSingleObject(FenceEvent, 1000);
        }
    }

    // Bot: Row 0 texel 0 is [vertexCount, strideBytes, frameSerial, drawCount].
    bool TryReadHeaderSerial(uint32& OutSerial, uint32& OutVertexCount)
    {
        void* Mapped = nullptr;
        const D3D12_RANGE ReadRange = { 0, sizeof(FLinearColor) };
        if (FAILED(ReadbackBuffer->Map(0, &ReadRange, &Mapped)) || !Mapped)
        {
            return false;
        }

        const FLinearColor* Header = static_cast<const FLinearColor*>(Mapped);
        OutSerial      = static_cast<uint32>(Header->B);
        OutVertexCount = static_cast<uint32>(Header->R);

        const D3D12_RANGE WrittenRange = { 0, 0 };
        ReadbackBuffer->Unmap(0, &WrittenRange);
        return true;
    }

    uint32 RowsFor(uint32 VertexCount) const
    {
        const uint32 Texels = VertexCount * kTexelsPerVertex;
        return kFirstVertexRow + (TextureWidth ? (Texels + TextureWidth - 1) / TextureWidth : 0);
    }

    void ReaderLoop()
    {
        while (!bStopRequested.load())
        {
            if (!bConnected)
            {
                if (!Connect())
                {
                    if (bConnectFailed.load())
                    {
                        return;
                    }
                    InterruptibleSleep(0.5);
                    continue;
                }
            }

            KickCopy(kFirstVertexRow);
            WaitCopyFence();
            if (bStopRequested.load())
            {
                break;
            }

            uint32 HeaderSerial = 0;
            uint32 HeaderVertexCount = 0;
            if (!TryReadHeaderSerial(HeaderSerial, HeaderVertexCount))
            {
                InterruptibleSleep(0.05);
                continue;
            }
            if (HeaderSerial == LastFrameSerial)
            {
                InterruptibleSleep(kHeaderPollSeconds);
                continue;
            }

            // Bot: Sized from the header rather than the whole texture, so a light frame costs what it
            // occupies. A publish landing between the two copies is caught by the row check in
            // ParseReadback and retried.
            CopiedRows = FMath::Min(RowsFor(HeaderVertexCount), TextureHeight);

            KickCopy(CopiedRows);
            WaitCopyFence();
            if (bStopRequested.load())
            {
                break;
            }

            if (ParseReadback())
            {
                FScopeLock Lock(&FrameLock);
                SharedFrame = MoveTemp(ParseFrame);
                bSharedFrameValid = true;
            }
        }
    }

    bool Connect()
    {
        if (!IsRHID3D12())
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [scene-geo] RHI is not D3D12"));
            bConnectFailed.store(true);
            return false;
        }

        ID3D12Device* Device = GetID3D12DynamicRHI()->RHIGetDevice(0);
        if (!Device)
        {
            return false;
        }

        HANDLE NamedHandle = nullptr;
        HRESULT Hr = Device->OpenSharedHandleByName(DefaultSharedName(), GENERIC_ALL, &NamedHandle);
        if (FAILED(Hr) || !NamedHandle)
        {
            return false;
        }

        Hr = Device->OpenSharedHandle(NamedHandle, IID_PPV_ARGS(SharedTexture.GetInitReference()));
        CloseHandle(NamedHandle);
        if (FAILED(Hr) || !SharedTexture.IsValid())
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [scene-geo] OpenSharedHandle failed: 0x%08X"), Hr);
            return false;
        }

        const D3D12_RESOURCE_DESC SharedDesc = SharedTexture->GetDesc();
        TextureWidth  = static_cast<uint32>(SharedDesc.Width);
        TextureHeight = static_cast<uint32>(SharedDesc.Height);

        const uint32 VertexRows = TextureHeight - kFirstVertexRow;
        MaxVertices = (VertexRows * TextureWidth) / kTexelsPerVertex;

        uint64 TotalBytes = 0;
        Device->GetCopyableFootprints(&SharedDesc, 0, 1, 0, &ReadbackFootprint, nullptr, nullptr, &TotalBytes);

        D3D12_COMMAND_QUEUE_DESC QueueDesc = {};
        QueueDesc.Type = D3D12_COMMAND_LIST_TYPE_COPY;

        D3D12_HEAP_PROPERTIES HeapProps = {};
        HeapProps.Type = D3D12_HEAP_TYPE_READBACK;

        D3D12_RESOURCE_DESC BufferDesc = {};
        BufferDesc.Dimension        = D3D12_RESOURCE_DIMENSION_BUFFER;
        BufferDesc.Width            = TotalBytes;
        BufferDesc.Height           = 1;
        BufferDesc.DepthOrArraySize = 1;
        BufferDesc.MipLevels        = 1;
        BufferDesc.Format           = DXGI_FORMAT_UNKNOWN;
        BufferDesc.SampleDesc.Count = 1;
        BufferDesc.Layout           = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        const bool bCreated =
            SUCCEEDED(Device->CreateCommandQueue(&QueueDesc, IID_PPV_ARGS(CopyQueue.GetInitReference())))
         && SUCCEEDED(Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_COPY,
                IID_PPV_ARGS(CopyAllocator.GetInitReference())))
         && SUCCEEDED(Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_COPY, CopyAllocator, nullptr,
                IID_PPV_ARGS(CopyList.GetInitReference())))
         && SUCCEEDED(Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(CopyFence.GetInitReference())))
         && SUCCEEDED(Device->CreateCommittedResource(&HeapProps, D3D12_HEAP_FLAG_NONE, &BufferDesc,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(ReadbackBuffer.GetInitReference())));

        FenceEvent = bCreated ? CreateEventW(nullptr, 0, 0, nullptr) : nullptr;

        if (!bCreated || !FenceEvent)
        {
            UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [scene-geo] Failed to create the copy-queue readback machinery"));
            ReleaseAll();
            bConnectFailed.store(true);
            return false;
        }

        CopyList->Close();

        bConnected = true;
        return true;
    }

    void KickCopy(uint32 RowCount)
    {
        CopyAllocator->Reset();
        CopyList->Reset(CopyAllocator, nullptr);

        D3D12_TEXTURE_COPY_LOCATION Src = {};
        Src.pResource        = SharedTexture;
        Src.Type             = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        Src.SubresourceIndex = 0;

        D3D12_TEXTURE_COPY_LOCATION Dst = {};
        Dst.pResource       = ReadbackBuffer;
        Dst.Type            = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        Dst.PlacedFootprint = ReadbackFootprint;

        D3D12_BOX SourceBox = {};
        SourceBox.right  = TextureWidth;
        SourceBox.bottom = FMath::Clamp(RowCount, 1u, TextureHeight);
        SourceBox.back   = 1;

        CopyList->CopyTextureRegion(&Dst, 0, 0, 0, &Src, &SourceBox);
        CopyList->Close();

        ID3D12CommandList* Lists[] = { CopyList.GetReference() };
        CopyQueue->ExecuteCommandLists(1, Lists);
        CopyQueue->Signal(CopyFence, ++FenceValue);
    }

    bool ParseReadback()
    {
        void* Mapped = nullptr;
        const D3D12_RANGE ReadRange = { 0, static_cast<SIZE_T>(ReadbackFootprint.Footprint.RowPitch) * CopiedRows };
        if (FAILED(ReadbackBuffer->Map(0, &ReadRange, &Mapped)) || !Mapped)
        {
            return false;
        }

        ON_SCOPE_EXIT
        {
            const D3D12_RANGE WrittenRange = { 0, 0 };
            ReadbackBuffer->Unmap(0, &WrittenRange);
        };

        const FLinearColor* Texels = static_cast<const FLinearColor*>(Mapped);
        const uint32 PitchInTexels = ReadbackFootprint.Footprint.RowPitch / kBytesPerTexel;
        const uint32 Width = TextureWidth;

        const FLinearColor& Header = Texels[0];
        const uint32 VertexCount = static_cast<uint32>(Header.R);
        const uint32 StrideBytes = static_cast<uint32>(Header.G);
        const uint32 FrameSerial = static_cast<uint32>(Header.B);
        // Bot: Clamped to the table the producer actually writes, not to the row: the side tables sit
        // past the draw table, so a torn header claiming more draws would read off the end of row 0.
        const uint32 DrawCount   = FMath::Min(static_cast<uint32>(Header.A), kMaxDraws);

        if (VertexCount == 0 || PitchInTexels == 0)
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
        if (RowsFor(VertexCount) > CopiedRows)
        {
            return false;
        }

        if (FrameSerial == LastFrameSerial)
        {
            return false;
        }

        FFrame& Target = ParseFrame;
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

        LastFrameSerial = FrameSerial;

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

        for (uint32 i = 0; i < VertexCount; ++i)
        {
            const uint32 FirstTexel = i * kTexelsPerVertex;

            const FLinearColor& A = Texels[(kFirstVertexRow + (FirstTexel       / Width)) * PitchInTexels + ( FirstTexel      % Width)];
            const FLinearColor& B = Texels[(kFirstVertexRow + ((FirstTexel + 1) / Width)) * PitchInTexels + ((FirstTexel + 1) % Width)];

            Target.Positions.Emplace(A.R, A.G, A.B);
            Target.UVs.Emplace(A.A, B.R);
            Target.Colors.Emplace(B.G, B.B, B.A);
        }

        return true;
    }
#endif
};

FFXSceneGeometryStream::FFXSceneGeometryStream()
    : Impl(MakeUnique<FImpl>())
{
}

FFXSceneGeometryStream::~FFXSceneGeometryStream()
{
    Reset();
}

void FFXSceneGeometryStream::Reset()
{
#if PLATFORM_WINDOWS
    FImpl* State = Impl.Get();

    State->bStopRequested.store(true);
    if (State->ReaderThread.IsValid())
    {
        State->ReaderThread.Wait();
        State->ReaderThread = TFuture<void>();
    }

    if (State->CopyFence.IsValid() && State->FenceEvent &&
        State->CopyFence->GetCompletedValue() < State->FenceValue)
    {
        State->CopyFence->SetEventOnCompletion(State->FenceValue, State->FenceEvent);
        WaitForSingleObject(State->FenceEvent, 2000);
    }

    State->ReleaseAll();
#endif
}

bool FFXSceneGeometryStream::Poll(FFrame& OutFrame)
{
#if PLATFORM_WINDOWS
    FImpl* State = Impl.Get();
    if (State->bConnectFailed.load())
    {
        return false;
    }

    if (!State->bReaderStarted)
    {
        State->bReaderStarted = true;
        State->ReaderThread = Async(EAsyncExecution::Thread, [State]()
        {
            State->ReaderLoop();
        });
    }

    FScopeLock Lock(&State->FrameLock);
    if (!State->bSharedFrameValid)
    {
        return false;
    }

    OutFrame = MoveTemp(State->SharedFrame);
    State->bSharedFrameValid = false;
    return true;
#else
    return false;
#endif
}
