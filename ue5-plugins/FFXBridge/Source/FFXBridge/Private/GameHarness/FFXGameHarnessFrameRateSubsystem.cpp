#include "GameHarness/FFXGameHarnessFrameRateSubsystem.h"

#include "GameHarness/FFXGameHarnessTraceChannel.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXGameHarnessFrameRateSubsystem)

bool UFFXGameHarnessFrameRateSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    return Super::ShouldCreateSubsystem(Outer)
        && !FPlatformMisc::GetEnvironmentVariable(FFXGameHarnessTraceChannel::LaunchFlag).IsEmpty();
}

bool UFFXGameHarnessFrameRateSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXGameHarnessFrameRateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (!Channel.Open())
    {
        UE_LOG(LogTemp, Warning, TEXT("[game-harness-frame-rate] can't open %s; ffx-game-harness sees no UE5 frame rate"), FFXGameHarnessFrameRateChannel::Name);
    }
}

void UFFXGameHarnessFrameRateSubsystem::Deinitialize()
{
    Channel.Close();
    Super::Deinitialize();
}

void UFFXGameHarnessFrameRateSubsystem::Tick(float DeltaTime)
{
    const double Now = FPlatformTime::Seconds();
    if (LastFrameSeconds == 0.0)
    {
        // Bot: The play world's first frame comes after its load, which isn't a frame time.
        LastFrameSeconds   = Now;
        WindowStartSeconds = Now;
        WindowStartFrame   = GFrameCounter;
        return;
    }

    const double Frame = Now - LastFrameSeconds;
    ShortestFrameSeconds = FMath::Min(ShortestFrameSeconds, Frame);
    LongestFrameSeconds  = FMath::Max(LongestFrameSeconds, Frame);
    LastFrameSeconds     = Now;

    const double Elapsed = Now - WindowStartSeconds;
    if (Elapsed < 1.0) return;

    Channel.Publish(static_cast<float>((GFrameCounter - WindowStartFrame) / Elapsed),
                    static_cast<float>(ShortestFrameSeconds * 1000.0), static_cast<float>(LongestFrameSeconds * 1000.0),
                    SecondsSinceUserInput(Now));
    WindowStartSeconds   = Now;
    WindowStartFrame     = GFrameCounter;
    ShortestFrameSeconds = TNumericLimits<double>::Max();
    LongestFrameSeconds  = 0.0;
}

// Bot: Slate stamps every key, button, stick and mouse event it receives with its own clock, FPlatformTime::Seconds.
TOptional<double> UFFXGameHarnessFrameRateSubsystem::SecondsSinceUserInput(double Now)
{
    if (!FSlateApplication::IsInitialized()) return {};
    const double LastInput = FSlateApplication::Get().GetLastUserInteractionTime();
    return LastInput > 0.0 ? TOptional<double>(FMath::Max(0.0, Now - LastInput)) : TOptional<double>();
}

TStatId UFFXGameHarnessFrameRateSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXGameHarnessFrameRateSubsystem, STATGROUP_Tickables);
}
