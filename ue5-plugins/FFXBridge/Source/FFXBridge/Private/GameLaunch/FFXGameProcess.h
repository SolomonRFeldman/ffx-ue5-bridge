#pragma once

#include "CoreMinimal.h"

class FFXInstall;

// Bot: FFX started through Fahrenheit's stage0 with no window, as launch-ffx.ps1 starts it, inside a job that ends with this
// process, crash included. Stage0 keeps FFX in a kill-on-close job of its own, so ending stage0 ends FFX.
class FFXGameProcess
{
public:
    FFXGameProcess() = default;
    ~FFXGameProcess();

    FFXGameProcess(const FFXGameProcess&) = delete;
    FFXGameProcess& operator=(const FFXGameProcess&) = delete;

    // Bot: Empty on success, else why it failed.
    FString Start(const FFXInstall& Install);

    bool   IsRunning() const;
    uint32 Pid() const { return ProcessId; }

private:
    void* Job       = nullptr;
    void* Process   = nullptr;
    uint32 ProcessId = 0;
};
