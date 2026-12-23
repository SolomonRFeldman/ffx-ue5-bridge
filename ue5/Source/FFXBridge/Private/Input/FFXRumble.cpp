#include "Input/FFXRumble.h"

#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

namespace
{
    // Bot: Mirrored by the mod's RumbleChannel.cs.
    constexpr TCHAR RumbleMemoryName[] = TEXT("FFX_UE5_Rumble");
    constexpr int32 RumbleMemorySize = 12;
    constexpr int32 CountOffset = 0;
    constexpr int32 LargeOffset = 4;
    constexpr int32 SmallOffset = 8;

    // Bot: FFX writes every tick, 33 ms apart; longer than a slow frame, short enough not to be felt as stuck.
    constexpr double StaleSeconds = 0.25;
    constexpr float UntilStopped = -1.0f;
}

void FFXRumble::Open()
{
    if (!Channel.Open(RumbleMemoryName, RumbleMemorySize, true))
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: couldn't open %s; the controller won't rumble."), RumbleMemoryName);
    }
    LastCount = Channel.ReadUInt32(CountOffset);
}

void FFXRumble::Close()
{
    Channel.Close();
}

void FFXRumble::Play(APlayerController& Player)
{
    const double Now = FPlatformTime::Seconds();
    const uint32 Count = Channel.ReadUInt32(CountOffset);
    if (Count != LastCount)
    {
        LastCount = Count;
        CountMovedSeconds = Now;
    }

    const bool bFresh = Now - CountMovedSeconds < StaleSeconds;
    Run(Player, Large, true, bFresh ? Channel.ReadFloat(LargeOffset) : 0.0f);
    Run(Player, Small, false, bFresh ? Channel.ReadFloat(SmallOffset) : 0.0f);
}

void FFXRumble::Run(APlayerController& Player, FMotor& Motor, bool bLarge, float Strength)
{
    if (Strength == Motor.Strength) return;
    Motor.Strength = Strength;
    const EDynamicForceFeedbackAction::Type Action = Strength > 0.0f ? EDynamicForceFeedbackAction::Start : EDynamicForceFeedbackAction::Stop;
    const uint64 Playing = Player.PlayDynamicForceFeedback(Strength, UntilStopped, bLarge, !bLarge, bLarge, !bLarge, Action, Motor.Feedback);
    if (Playing) Motor.Feedback = Playing;
}
