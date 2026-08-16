#include "SceneCapture/FFXSceneGeometryStream.h"

#include "Async/Async.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeLock.h"
#include "SceneCapture/FFXSceneFrameParser.h"

#include <atomic>

#if PLATFORM_WINDOWS
#include "ID3D12DynamicRHI.h"
#include "d3d12.h"
#endif

namespace
{
    constexpr double kHeaderPollSeconds = 0.003;
    constexpr uint32 kBytesPerTexel     = 16;
}

const TCHAR* FFXSceneGeometryStream::DefaultSharedName()
{
    return TEXT("FFX_GPU_SceneGeometry");
}

// Bot: The D3D12 transport: opens the shared texture, copies rows into a readback buffer on its own
// copy queue, and hands the mapped texels to FFXSceneFrameParser.
struct FFXSceneGeometryStream::FImpl
{
    FFXSceneFrameParser Parser;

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

    // Bot: How far into the readback buffer a copy has reached, so Map's read range covers the static
    // rows as well as the frame's - they are copied by separate calls into the same buffer.
    uint64 ReadbackBytes   = 0;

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
        const uint32 Texels = VertexCount * FFXSceneFrameParser::TexelsPerVertex;
        return FFXSceneFrameParser::FirstVertexRow
             + (TextureWidth ? (Texels + TextureWidth - 1) / TextureWidth : 0);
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

            KickCopy(FFXSceneFrameParser::FirstVertexRow);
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
            if (HeaderSerial == Parser.LastFrameSerial())
            {
                InterruptibleSleep(kHeaderPollSeconds);
                continue;
            }

            // Bot: Sized from the header rather than the whole texture, so a light frame costs what it
            // occupies. A publish landing between the two copies is caught by the row check in Parse
            // and retried.
            CopiedRows = FMath::Min(RowsFor(HeaderVertexCount), TextureHeight);

            KickCopy(CopiedRows);
            WaitCopyFence();
            if (bStopRequested.load())
            {
                break;
            }

            // Bot: Reads the draw table the copy just landed, so Parse below indexes rows that are
            // actually present.
            CopyStaticRows();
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

        const uint32 VertexRows = TextureHeight - FFXSceneFrameParser::FirstVertexRow;
        MaxVertices = (VertexRows * TextureWidth) / FFXSceneFrameParser::TexelsPerVertex;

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
        KickCopyRows(0, FMath::Clamp(RowCount, 1u, TextureHeight));
    }

    // Bot: Rows land at their own offset in the readback buffer, so any range is indexed by the same
    // arithmetic regardless of which copy fetched it.
    void KickCopyRows(uint32 FirstRow, uint32 EndRow)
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
        SourceBox.top    = FirstRow;
        SourceBox.bottom = FMath::Clamp(EndRow, FirstRow + 1, TextureHeight);
        SourceBox.back   = 1;

        CopyList->CopyTextureRegion(&Dst, 0, FirstRow, 0, &Src, &SourceBox);
        CopyList->Close();

        ID3D12CommandList* Lists[] = { CopyList.GetReference() };
        CopyQueue->ExecuteCommandLists(1, Lists);
        CopyQueue->Signal(CopyFence, ++FenceValue);

        ReadbackBytes = FMath::Max(
            ReadbackBytes,
            static_cast<uint64>(ReadbackFootprint.Footprint.RowPitch) * SourceBox.bottom);
    }

    // Bot: The frame copy never reaches the static region's rows; they are copied here once each, as
    // the draw table starts pointing at them.
    void CopyStaticRows()
    {
        void* Mapped = nullptr;
        const D3D12_RANGE ReadRange = { 0, static_cast<SIZE_T>(ReadbackFootprint.Footprint.RowPitch) };
        if (FAILED(ReadbackBuffer->Map(0, &ReadRange, &Mapped)) || !Mapped)
        {
            return;
        }

        uint32 FirstRow = 0;
        uint32 EndRow   = 0;
        const bool bFetch = Parser.PlanStaticFetch(
            static_cast<const FLinearColor*>(Mapped), TextureWidth, MaxVertices, FirstRow, EndRow);

        const D3D12_RANGE WrittenRange = { 0, 0 };
        ReadbackBuffer->Unmap(0, &WrittenRange);

        if (!bFetch)
        {
            return;
        }

        KickCopyRows(FirstRow, EndRow);
        WaitCopyFence();
    }

    bool ParseReadback()
    {
        void* Mapped = nullptr;
        const D3D12_RANGE ReadRange = { 0, static_cast<SIZE_T>(ReadbackBytes) };
        if (FAILED(ReadbackBuffer->Map(0, &ReadRange, &Mapped)) || !Mapped)
        {
            return false;
        }

        const bool bParsed = Parser.Parse(
            static_cast<const FLinearColor*>(Mapped),
            ReadbackFootprint.Footprint.RowPitch / kBytesPerTexel,
            TextureWidth, MaxVertices, CopiedRows, ParseFrame);

        const D3D12_RANGE WrittenRange = { 0, 0 };
        ReadbackBuffer->Unmap(0, &WrittenRange);
        return bParsed;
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
