#include "Sync/FFXEditorBackgroundThrottle.h"

#if WITH_EDITOR
#include "Editor.h"
#endif

void FFXEditorBackgroundThrottle::Suspend()
{
#if WITH_EDITOR
    if (OverrideHandle.IsValid() || !GEditor) return;

    UEditorEngine::FShouldDisableCPUThrottling Override = UEditorEngine::FShouldDisableCPUThrottling::CreateLambda([] { return true; });
    OverrideHandle = Override.GetHandle();
    GEditor->ShouldDisableCPUThrottlingDelegates.Add(MoveTemp(Override));
#endif
}

void FFXEditorBackgroundThrottle::Restore()
{
#if WITH_EDITOR
    if (!OverrideHandle.IsValid()) return;

    if (GEditor)
    {
        const FDelegateHandle Handle = OverrideHandle;
        GEditor->ShouldDisableCPUThrottlingDelegates.RemoveAll(
            [Handle](const UEditorEngine::FShouldDisableCPUThrottling& Delegate) { return Delegate.GetHandle() == Handle; });
    }
    OverrideHandle.Reset();
#endif
}
