#include "Input/FFXRumble.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

namespace
{
    // Bot: FFX writes every tick, 33 ms apart; longer than a slow frame, short enough not to be felt as stuck.
    constexpr double StaleSeconds = 0.25;
    constexpr float UntilStopped = -1.0f;
}

void FFXRumble::Open(UFFXChannelSubsystem& Channels)
{
    Receiver = Channels.ReceiveState<FFFXRumbleState>(TEXT("ffx.rumble"));
}

void FFXRumble::Play(APlayerController& Player)
{
    const double Now = FPlatformTime::Seconds();
    FFFXRumbleState Sent;
    if (Receiver.TryGet(Sent))
    {
        if (LastCount && *LastCount != Sent.Count) CountMovedSeconds = Now;
        LastCount = Sent.Count;
    }

    const bool bFresh = Now - CountMovedSeconds < StaleSeconds;
    Run(Player, Large, true, bFresh ? Sent.Large : 0.0f);
    Run(Player, Small, false, bFresh ? Sent.Small : 0.0f);
}

void FFXRumble::Run(APlayerController& Player, FMotor& Motor, bool bLarge, float Strength)
{
    if (Strength == Motor.Strength) return;
    Motor.Strength = Strength;
    const EDynamicForceFeedbackAction::Type Action = Strength > 0.0f ? EDynamicForceFeedbackAction::Start : EDynamicForceFeedbackAction::Stop;
    const uint64 Playing = Player.PlayDynamicForceFeedback(Strength, UntilStopped, bLarge, !bLarge, bLarge, !bLarge, Action, Motor.Feedback);
    if (Playing) Motor.Feedback = Playing;
}
