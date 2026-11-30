#pragma once

#include "CoreMinimal.h"
#include "HAL/Runnable.h"
#include <atomic>

class FRunnableThread;
class FEvent;
struct ID3D12Device;
struct ID3D12Fence;

// Bot: Lets UE5's graphics queue wait for an FFX mirror frame while its game thread never does: the queue
// waits on a fence of UE5's own, which a watcher thread signals as soon as FFX's mirror fence reaches the frame, or
// when the cap runs out. A capped frame shows the frame's mirror textures as FFX left them, so the GPU never stalls long on FFX.
class FFXMirrorGate : public FRunnable
{
public:
    FFXMirrorGate(ID3D12Device* Device, ID3D12Fence* InMirrorFence, double InCapSeconds);
    virtual ~FFXMirrorGate() override;

    bool IsValid() const { return GateFence != nullptr && Thread != nullptr; }

    // Bot: Game thread. Queues the GPU wait ahead of this frame's rendering.
    void WaitOnGpu(uint64 MirrorValue);

    virtual uint32 Run() override;
    virtual void Stop() override;

private:
    struct FRequest
    {
        uint64 MirrorValue = 0;
        uint64 GateValue = 0;
        double DeadlineSeconds = 0.0;
    };

    ID3D12Fence* MirrorFence = nullptr;
    ID3D12Fence* GateFence = nullptr;
    void* CompletionEvent = nullptr;
    double CapSeconds = 0.0;

    FCriticalSection RequestLock;
    TArray<FRequest> Requests;
    uint64 NextGateValue = 0;
    FEvent* WakeEvent = nullptr;
    FRunnableThread* Thread = nullptr;
    std::atomic<bool> bStopping { false };
    int32 CappedFrames = 0;

    bool TakeRequest(FRequest& Out);
    bool WaitForMirror(const FRequest& Request) const;
};
