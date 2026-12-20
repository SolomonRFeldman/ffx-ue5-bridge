#include "SceneCapture/FFXMirrorFence.h"

#include "RHI.h"

#if PLATFORM_WINDOWS
#include "ID3D12DynamicRHI.h"
#include "d3d12.h"
#endif

#include "SceneCapture/FFXMirrorGate.h"

namespace
{
    const TCHAR* FenceSharedName = TEXT("FFX_GPU_SceneMirrorFence");

    constexpr double RetryIntervalSeconds = 1.0;
}

FFXMirrorFence::FFXMirrorFence() = default;

FFXMirrorFence::~FFXMirrorFence()
{
    Gate.Reset();
#if PLATFORM_WINDOWS
    if (Fence)
    {
        static_cast<ID3D12Fence*>(Fence)->Release();
        Fence = nullptr;
    }
#endif
}

void FFXMirrorFence::WaitOnGpu(uint64 Value, double CapSeconds)
{
#if PLATFORM_WINDOWS
    if (!EnsureOpen()) return;
    if (!Gate)
    {
        Gate = MakeUnique<FFXMirrorGate>(GetID3D12DynamicRHI()->RHIGetDevice(0), static_cast<ID3D12Fence*>(Fence), CapSeconds);
    }
    Gate->WaitOnGpu(Value);
#endif
}

bool FFXMirrorFence::EnsureOpen()
{
#if PLATFORM_WINDOWS
    // Bot: A shared fence reads UINT64_MAX for good once FFX exits, or once any process that had it open dies mid-use.
    // FFX then shares a new one under the same name, which it can only do once this side has let go of the dead one,
    // so the reopen waits a retry interval.
    if (Fence && static_cast<ID3D12Fence*>(Fence)->GetCompletedValue() == UINT64_MAX)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [mirror-fence] FFX's fence died; reopening once FFX shares a new one"));
        Gate.Reset();
        static_cast<ID3D12Fence*>(Fence)->Release();
        Fence = nullptr;
        NextRetrySeconds = FPlatformTime::Seconds() + RetryIntervalSeconds;
    }
    if (Fence)
    {
        return true;
    }

    const double Now = FPlatformTime::Seconds();
    if (Now < NextRetrySeconds)
    {
        return false;
    }
    NextRetrySeconds = Now + RetryIntervalSeconds;

    if (!IsRHID3D12())
    {
        return false;
    }

    ID3D12Device* Device = GetID3D12DynamicRHI()->RHIGetDevice(0);
    if (!Device)
    {
        return false;
    }

    HANDLE NamedHandle = nullptr;
    if (FAILED(Device->OpenSharedHandleByName(FenceSharedName, GENERIC_ALL, &NamedHandle)) || !NamedHandle)
    {
        return false;
    }

    ID3D12Fence* OpenedFence = nullptr;
    const HRESULT Hr = Device->OpenSharedHandle(NamedHandle, IID_PPV_ARGS(&OpenedFence));
    CloseHandle(NamedHandle);
    if (FAILED(Hr) || !OpenedFence)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [mirror-fence] OpenSharedHandle failed: 0x%08X"), Hr);
        return false;
    }
    if (OpenedFence->GetCompletedValue() == UINT64_MAX)
    {
        OpenedFence->Release();
        return false;
    }

    Fence = OpenedFence;
    if (!bReportedOpen)
    {
        bReportedOpen = true;
        UE_LOG(LogTemp, Log, TEXT("FFXBridge: [mirror-fence] open; pairing gated on GPU completion"));
    }
    return true;
#else
    return false;
#endif
}
