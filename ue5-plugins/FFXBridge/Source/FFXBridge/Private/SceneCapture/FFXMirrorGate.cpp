#include "SceneCapture/FFXMirrorGate.h"

#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HAL/RunnableThread.h"
#include "ID3D12DynamicRHI.h"
#include "RenderingThread.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <windows.h>
#include <d3d12.h>
#include "Windows/HideWindowsPlatformTypes.h"

FFXMirrorGate::FFXMirrorGate(ID3D12Device* Device, ID3D12Fence* InMirrorFence, double InCapSeconds)
    : MirrorFence(InMirrorFence)
    , CapSeconds(InCapSeconds)
{
    MirrorFence->AddRef();
    if (FAILED(Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&GateFence))))
    {
        GateFence = nullptr;
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [mirror-gate] couldn't create UE5's gate fence; the GPU won't wait for FFX's frames"));
        return;
    }
    CompletionEvent = CreateEventW(nullptr, false, false, nullptr);
    if (!CompletionEvent)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [mirror-gate] couldn't create the completion event; the GPU won't wait for FFX's frames"));
        return;
    }
    WakeEvent = FPlatformProcess::GetSynchEventFromPool(false);
    Thread = FRunnableThread::Create(this, TEXT("FFXMirrorGate"));
}

FFXMirrorGate::~FFXMirrorGate()
{
    if (Thread)
    {
        Thread->Kill(true);
        delete Thread;
    }
    if (GateFence)
    {
        GateFence->Signal(NextGateValue);
        GateFence->Release();
    }
    if (WakeEvent) FPlatformProcess::ReturnSynchEventToPool(WakeEvent);
    if (CompletionEvent) CloseHandle(CompletionEvent);
    MirrorFence->Release();
}

void FFXMirrorGate::WaitOnGpu(uint64 MirrorValue)
{
    if (!IsValid()) return;

    uint64 GateValue;
    {
        FScopeLock Lock(&RequestLock);
        GateValue = ++NextGateValue;
        Requests.Add({ MirrorValue, GateValue, FPlatformTime::Seconds() + CapSeconds });
    }
    WakeEvent->Trigger();

    ID3D12Fence* Gate = GateFence;
    Gate->AddRef();
    ENQUEUE_RENDER_COMMAND(FFXMirrorGateWait)([Gate, GateValue](FRHICommandListImmediate&)
    {
        GetID3D12DynamicRHI()->RHIRunOnQueue(ED3D12RHIRunOnQueueType::Graphics, [Gate, GateValue](ID3D12CommandQueue* Queue)
        {
            Queue->Wait(Gate, GateValue);
            Gate->Release();
        }, false);
    });
}

bool FFXMirrorGate::TakeRequest(FRequest& Out)
{
    FScopeLock Lock(&RequestLock);
    if (Requests.Num() == 0) return false;
    Out = Requests[0];
    Requests.RemoveAt(0, EAllowShrinking::No);
    return true;
}

uint32 FFXMirrorGate::Run()
{
    while (!bStopping)
    {
        FRequest Request;
        if (!TakeRequest(Request))
        {
            WakeEvent->Wait(5);
            continue;
        }

        if (!WaitForMirror(Request) && ++CappedFrames % 30 == 1)
        {
            UE_LOG(LogTemp, Warning,
                TEXT("FFXBridge: [mirror-gate] FFX hadn't finished frame %llu after %.0f ms; its mirror textures show as FFX left them (%d so far)"),
                Request.MirrorValue, CapSeconds * 1000.0, CappedFrames);
        }
        GateFence->Signal(Request.GateValue);
    }
    return 0;
}

bool FFXMirrorGate::WaitForMirror(const FRequest& Request) const
{
    // Bot: The completion event can still hold the late wake of an earlier request that hit the cap, so a wake only
    // counts once the fence has really reached this frame.
    while (MirrorFence->GetCompletedValue() < Request.MirrorValue)
    {
        const double Remaining = Request.DeadlineSeconds - FPlatformTime::Seconds();
        if (Remaining <= 0.0 || FAILED(MirrorFence->SetEventOnCompletion(Request.MirrorValue, CompletionEvent)))
        {
            return false;
        }
        WaitForSingleObject(CompletionEvent, static_cast<DWORD>(FMath::CeilToInt(Remaining * 1000.0)));
    }
    return true;
}

void FFXMirrorGate::Stop()
{
    bStopping = true;
    if (WakeEvent) WakeEvent->Trigger();
}
