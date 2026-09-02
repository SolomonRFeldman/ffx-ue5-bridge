#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"

#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"

FFFXActorClipPlayer::FFFXActorClipPlayer(int32 InSlot, TSharedRef<FFFXMotionClipLibrary> InLibrary)
    : Library(MoveTemp(InLibrary))
    , Slot(InSlot)
    , Held(MakeShared<TArray<FMatrix>>(Library->GetRestLocals()))
{
}

void FFFXActorClipPlayer::Update(float DeltaSeconds, uint32 Tick, const FFFXActorClipStart* Start)
{
    if (Tick != LastTick)
    {
        LastTick = Tick;
        SecondsSinceTick = 0.0f;
    }
    else
    {
        SecondsSinceTick += DeltaSeconds;
    }
    SecondsSinceSwitch += DeltaSeconds;

    if (!Start)
    {
        Fail(FString::Printf(TEXT("slot %d has no clip yet"), Slot));
        return;
    }

    if (Start->Version != Current.Version) StartClip(*Start);
    if (!Pose.Sampler.IsValid()) return;

    // Bot: Signed, because the record is stamped with the tick its own update is about to publish.
    const int64 TicksIntoClip = FMath::Max<int64>(0, int64(Tick) - int64(Current.StartTick));
    const float SubTick       = FMath::Clamp(SecondsSinceTick * FFFXMotionClip::FramesPerSecond, 0.0f, 1.0f);
    PlaceFrame(float(TicksIntoClip) + SubTick);

    Pose.BlendWeight = Current.BlendFrames <= 1 ? 1.0f
                     : FMath::Clamp(SecondsSinceSwitch * FFFXMotionClip::FramesPerSecond / Current.BlendFrames, 0.0f, 1.0f);
}

void FFFXActorClipPlayer::StartClip(const FFFXActorClipStart& Start)
{
    if (Pose.Sampler.IsValid())
    {
        const TSharedRef<TArray<FMatrix>> Next = MakeShared<TArray<FMatrix>>(*Held);
        Pose.Sampler->WriteDriven(Pose.FrameA, *Next);
        Held = Next;
    }

    Current = Start;
    Pose.Sampler.Reset();
    Pose.Held = Held;

    Pose.Sampler = Library->Find(Start.BankKey, Start.ClipIndex);
    if (!Pose.Sampler.IsValid())
    {
        Fail(FString::Printf(TEXT("clip %s not loaded"), *Start.ClipKey()));
        return;
    }

    // Bot: Scripts can end a clip past its data (c101 in Zanarkand: 940-1526 of 1525); FFX's unbounded
    // decoder (FUN_008393c0) then reads past the stream. We hold the last frame instead.
    Current.EndFrame = FMath::Min(Current.EndFrame, Pose.Sampler->GetFrameCount());

    ++Pose.SwitchSerial;
    SecondsSinceSwitch = 0.0f;
    LastFailure.Reset();
}

void FFFXActorClipPlayer::PlaceFrame(float FramesIntoClip)
{
    const int32 Length = Current.EndFrame - Current.StartFrame;

    if (Current.IsCyclic())
    {
        const float Position = FMath::Fmod(FramesIntoClip, float(Length));
        const int32 Offset   = FMath::Min(FMath::FloorToInt32(Position), Length - 1);

        Pose.FrameA     = Current.StartFrame + Offset;
        Pose.FrameB     = Offset + 1 < Length ? Pose.FrameA + 1 : Current.StartFrame;
        Pose.FrameAlpha = Position - Offset;
        return;
    }

    const int32 LastFrame = Current.EndFrame - 1;
    const int32 Offset    = FMath::FloorToInt32(FramesIntoClip);

    if (Current.StartFrame + Offset >= LastFrame)
    {
        Pose.FrameA = Pose.FrameB = LastFrame;
        Pose.FrameAlpha = 0.0f;
    }
    else
    {
        Pose.FrameA     = Current.StartFrame + Offset;
        Pose.FrameB     = Pose.FrameA + 1;
        Pose.FrameAlpha = FramesIntoClip - Offset;
    }
}

void FFFXActorClipPlayer::Fail(const FString& Reason)
{
    if (Reason == LastFailure) return;
    LastFailure = Reason;
    UE_LOG(LogTemp, Error, TEXT("[actor-animation] holding pose: %s"), *Reason);
}
