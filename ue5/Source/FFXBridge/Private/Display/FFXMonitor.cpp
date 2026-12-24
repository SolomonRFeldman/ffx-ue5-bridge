#include "Display/FFXMonitor.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "UnrealClient.h"

namespace
{
    TOptional<FFXMonitor> FirstWhere(TFunctionRef<bool(const FFXMonitor&)> Matches)
    {
        const TArray<FFXMonitor> Monitors = FFXMonitor::LeftToRight();
        const FFXMonitor* Found = Monitors.FindByPredicate(Matches);
        return Found ? TOptional<FFXMonitor>(*Found) : TOptional<FFXMonitor>();
    }
}

TArray<FFXMonitor> FFXMonitor::LeftToRight()
{
    TArray<FFXMonitor> Monitors;
    if (!FSlateApplication::IsInitialized()) return Monitors;

    FDisplayMetrics Metrics;
    FSlateApplication::Get().GetCachedDisplayMetrics(Metrics);
    for (int32 Index = 0; Index < Metrics.MonitorInfo.Num(); ++Index)
    {
        const FMonitorInfo& Info = Metrics.MonitorInfo[Index];
        Monitors.Add({ Info.ID, Info.FriendlyName.IsEmpty() ? Info.Name : Info.FriendlyName, Index, FIntPoint(Info.DisplayRect.Left, Info.DisplayRect.Top) });
    }
    Monitors.Sort([](const FFXMonitor& A, const FFXMonitor& B)
    {
        return A.TopLeft.X != B.TopLeft.X ? A.TopLeft.X < B.TopLeft.X : A.TopLeft.Y < B.TopLeft.Y;
    });
    return Monitors;
}

TOptional<FFXMonitor> FFXMonitor::Find(const FString& Id)
{
    return FirstWhere([&Id](const FFXMonitor& Each) { return Each.Id == Id; });
}

TOptional<FFXMonitor> FFXMonitor::OfGameWindow()
{
    const FViewport* Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
    if (!Viewport) return {};
    return FirstWhere([Index = Viewport->GetCurrentMonitorIndex()](const FFXMonitor& Each) { return Each.Index == Index; });
}
