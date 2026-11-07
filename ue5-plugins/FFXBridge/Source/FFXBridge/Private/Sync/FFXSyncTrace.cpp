#include "Sync/FFXSyncTrace.h"

#include "Engine/World.h"
#include "HAL/PlatformAtomics.h"
#include "Misc/CoreDelegates.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
    constexpr int32 HeaderBytes     = 64;
    constexpr int32 RecordBytes     = 32;
    constexpr int32 RecordCount     = 1 << 16;
    constexpr int32 ProbeMaskOffset = 4;

    uint8* Base = nullptr;
}

void FFXSyncTrace::Open()
{
    const DWORD Size = HeaderBytes + RecordBytes * RecordCount;
    HANDLE Handle = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, Size, TEXT("FFX_UE5_SyncTrace"));
    checkf(Handle, TEXT("FFXSyncTrace: CreateFileMapping failed (%d)"), GetLastError());
    Base = static_cast<uint8*>(MapViewOfFile(Handle, FILE_MAP_WRITE, 0, 0, Size));
    checkf(Base, TEXT("FFXSyncTrace: MapViewOfFile failed (%d)"), GetLastError());

    FWorldDelegates::OnWorldTickStart.AddLambda([](UWorld* World, ELevelTick, float)
    {
        if (World && World->IsGameWorld()) Mark(EFFXSyncTraceEvent::UeWorldTickStart, static_cast<uint32>(GFrameCounter));
    });
    FCoreDelegates::OnEndFrame.AddLambda([]
    {
        Mark(EFFXSyncTraceEvent::UeEndFrame, static_cast<uint32>(GFrameCounter));
    });
    FCoreDelegates::OnEndFrameRT.AddLambda([]
    {
        Mark(EFFXSyncTraceEvent::UeRtEndFrame, static_cast<uint32>(GFrameCounterRenderThread));
    });
}

void FFXSyncTrace::Mark(EFFXSyncTraceEvent Event, uint32 A, uint32 B, uint32 C)
{
    if (!Base) return;

    const uint64 Stamp = FPlatformTime::Cycles64();
    const int32  Index = FPlatformAtomics::InterlockedIncrement(reinterpret_cast<volatile int32*>(Base)) - 1;
    uint8* Record = Base + HeaderBytes + (Index & (RecordCount - 1)) * RecordBytes;

    *reinterpret_cast<uint64*>(Record)      = Stamp;
    *reinterpret_cast<uint32*>(Record + 8)  = static_cast<uint32>(Event);
    *reinterpret_cast<uint32*>(Record + 12) = A;
    *reinterpret_cast<uint32*>(Record + 16) = B;
    *reinterpret_cast<uint32*>(Record + 20) = C;
    FPlatformAtomics::AtomicStore(reinterpret_cast<volatile int32*>(Record + 24), Index + 1);
}

uint32 FFXSyncTrace::ProbeButtonMask()
{
    return Base ? *reinterpret_cast<const volatile uint32*>(Base + ProbeMaskOffset) : 0;
}
