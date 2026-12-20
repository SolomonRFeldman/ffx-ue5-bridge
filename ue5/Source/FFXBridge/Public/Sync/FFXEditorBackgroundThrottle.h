#pragma once

#include "CoreMinimal.h"

// Bot: Holds the editor's background CPU throttle off while UE5 clocks FFX. The throttled editor runs at a few frames a
// second whenever another window has focus, and FFX in lockstep would slow down with it. Goes through the editor's
// throttle-override delegates, so the user's preference is never touched or saved.
class FFXBRIDGE_API FFXEditorBackgroundThrottle
{
public:
    void Suspend();
    void Restore();

private:
    FDelegateHandle OverrideHandle;
};
