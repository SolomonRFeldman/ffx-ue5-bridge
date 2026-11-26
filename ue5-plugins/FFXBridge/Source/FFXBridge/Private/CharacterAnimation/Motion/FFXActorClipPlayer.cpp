#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"

#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"

void FFFXActorClipPose::SampleJointPose(TArray<FTransform>& OutComponentPose) const
{
    Sampler->SampleJointPose(FrameA, FrameB, FrameAlpha, OutComponentPose, Held.Get());
    if (BlendWeight < 1.0f && BlendFrom) Sampler->BlendFrom(*BlendFrom, BlendWeight, OutComponentPose);
}

FFFXActorClipPlayer::FFFXActorClipPlayer(TSharedRef<FFFXMotionClipLibrary> InLibrary)
    : Library(MoveTemp(InLibrary))
    , Held(MakeShared<TArray<FMatrix>>(Library->GetRestLocals()))
{
    Pose.Sampler = Library->GetRestSampler();
    Pose.Held    = Held;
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

    if (!Start) return;

    if (Start->Version != Current.Version) StartClip(*Start);
    if (!Pose.Sampler.IsValid()) return;

    // Bot: Signed, because the record is stamped with the tick its own update is about to publish.
    const int64 TicksIntoClip = FMath::Max<int64>(0, int64(Tick) - int64(Current.StartTick));
    const float SubTick       = FMath::Clamp(SecondsSinceTick * FFFXMotionClip::FramesPerSecond, 0.0f, 1.0f);
    const float FramesIntoClip = float(TicksIntoClip) + SubTick;
    PlaceFrame(FramesIntoClip);

    // Bot: FFX steps its blend (FUN_008395b0) in the update that starts the clip, so that update already shows 1/n.
    Pose.BlendWeight = Current.BlendFrames <= 1 ? 1.0f : FMath::Min((FramesIntoClip + 1.0f) / Current.BlendFrames, 1.0f);
}

void FFFXActorClipPlayer::StartClip(const FFFXActorClipStart& Start)
{
    // Bot: The rest pose held before the first clip was never FFX's, so nothing blends from it.
    TSharedPtr<const TArray<FTransform>> BlendFrom;
    if (Pose.Sampler.IsValid() && Current.Version != 0) BlendFrom = ShownLocalPose();
    Pose.BlendFrom = MoveTemp(BlendFrom);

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

    LastFailure.Reset();
}

TSharedRef<const TArray<FTransform>> FFFXActorClipPlayer::ShownLocalPose() const
{
    TArray<FTransform> Shown;
    Pose.SampleJointPose(Shown);

    const TSharedRef<TArray<FTransform>> Local = MakeShared<TArray<FTransform>>();
    Pose.Sampler->ToLocal(Shown, *Local);
    return Local;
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
