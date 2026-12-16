#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"

#include "CharacterAnimation/Motion/FFXMotionBankKey.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"

void FFFXActorClipPose::SampleJointPose(TArray<FTransform>& OutComponentPose, const TArray<int32>* Joints) const
{
    Sampler->SampleJointPose(FrameA, FrameB, FrameAlpha, OutComponentPose, Held.Get(), Joints);
    if (BlendWeight < 1.0f && BlendFrom) Sampler->BlendFrom(*BlendFrom, BlendWeight, OutComponentPose, Joints);
}

bool FFFXActorClipPose::LoopsEndlessly() const
{
    return Clip.LoopMode == 0 && Clip.StartFrame == 0 && Clip.EndFrame == Sampler->GetFrameCount();
}

// Bot: A crossfade can turn a joint far, so it is blended along its arc, as SampleJointPose does.
void FFFXActorClipPose::SampleJointPositions(TArray<FVector>& OutPositions, const TArray<int32>& Joints) const
{
    if (BlendWeight >= 1.0f || !BlendFrom)
    {
        Sampler->SampleJointPositions(FrameA, FrameB, FrameAlpha, OutPositions, *Held, Joints);
        return;
    }

    TArray<FTransform> Pose;
    SampleJointPose(Pose, &Joints);
    OutPositions.SetNumUninitialized(Pose.Num());
    for (const int32 Joint : Joints) OutPositions[Joint] = Pose[Joint].GetLocation();
}

FFFXActorClipPlayer::FFFXActorClipPlayer(TSharedRef<FFFXMotionClipLibrary> InLibrary)
    : Library(MoveTemp(InLibrary))
    , Held(MakeShared<TArray<FMatrix>>(Library->GetRestLocals()))
{
    Pose.Sampler = Library->GetRestSampler();
    Pose.Held    = Held;
}

float FFFXActorClipPlayer::StepsMissedBefore(const FFFXActorClipShown& Next) const
{
    const float HalfLoop = 0.5f * (Pose.Clip.EndFrame - Pose.Clip.StartFrame);
    return FMath::Wrap(Next.Frame - CurrentShown.Frame - CurrentShown.Step, -HalfLoop, HalfLoop);
}

void FFFXActorClipPlayer::Update(float DeltaSeconds, uint32 Tick, const FFFXActorClipRecord* Clip)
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

    if (!Clip) return;

    if (Clip->Start.Version != Pose.Clip.Version)
    {
        if (!StartClip(Clip->Start, Clip->Shown.Tick)) return;
        UnloopedFrameAtTick = Clip->Shown.Frame;
    }
    else if (Clip->Shown.Tick != CurrentShown.Tick)
    {
        UnloopedFrameAtTick += CurrentShown.Step + StepsMissedBefore(Clip->Shown);
    }
    if (Pose.Clip.Version == 0) return;

    CurrentShown = Clip->Shown;

    const float SubTick       = FMath::Clamp(SecondsSinceTick * FFFXMotionClip::FramesPerSecond, 0.0f, 1.0f);
    const float StepSinceTick = CurrentShown.Tick == Tick ? CurrentShown.Step * SubTick : 0.0f;
    PlaceFrame(CurrentShown.Frame + StepSinceTick);
    Pose.UnloopedFrame = UnloopedFrameAtTick + StepSinceTick;

    // Bot: FFX steps its blend (FUN_008395b0) once per update whatever the actor's speed, starting in the update that
    // first shows the clip, so that update already shows 1/n.
    const float TicksShown = float(FMath::Max<int64>(0, int64(Tick) - int64(CurrentFirstShownTick))) + SubTick;
    Pose.BlendWeight = Pose.Clip.BlendFrames <= 1 ? 1.0f : FMath::Min((TicksShown + 1.0f) / Pose.Clip.BlendFrames, 1.0f);
    Pose.RoomMotionWeight = FMath::Lerp(BlendFromRoomMotionWeight, FFXMotionBankKey::IsRoomOwned(Pose.Clip.BankKey) ? 1.0f : 0.0f, Pose.BlendFrom ? Pose.BlendWeight : 1.0f);
}

// Bot: Until the clip is ready the actor holds the pose it shows, and each update asks for the clip again.
bool FFFXActorClipPlayer::StartClip(const FFFXActorClipStart& Start, uint32 FirstShownTick)
{
    FString Error;
    const TSharedPtr<const FFFXMotionClipSampler> Sampler = Library->Find(Start.BankKey, Start.ClipIndex, Error);
    if (!Sampler.IsValid())
    {
        Fail(FString::Printf(TEXT("clip %s not loaded: %s"), *Start.ClipKey(), *Error));
        return false;
    }

    // Bot: The rest pose held before the first clip was never FFX's, so nothing blends from it.
    Pose.BlendFrom = Pose.Clip.Version != 0 ? ShownLocalPose() : TSharedPtr<const TArray<FTransform>>();

    const TSharedRef<TArray<FMatrix>> Next = MakeShared<TArray<FMatrix>>(*Held);
    Pose.Sampler->WriteDriven(Pose.FrameA, *Next);
    Held = Next;

    Pose.Clip = Start;
    BlendFromRoomMotionWeight = Pose.RoomMotionWeight;
    CurrentFirstShownTick = FirstShownTick;
    Pose.Sampler = Sampler;
    Pose.Held = Held;

    // Bot: Scripts can end a clip past its data (c101 in Zanarkand: 940-1526 of 1525); FFX's unbounded
    // decoder (FUN_008393c0) then reads past the stream. We hold the last frame instead.
    Pose.Clip.EndFrame = FMath::Min(Pose.Clip.EndFrame, Sampler->GetFrameCount());

    LastFailure.Reset();
    return true;
}

TSharedRef<const TArray<FTransform>> FFFXActorClipPlayer::ShownLocalPose() const
{
    TArray<FTransform> Shown;
    Pose.SampleJointPose(Shown);

    const TSharedRef<TArray<FTransform>> Local = MakeShared<TArray<FTransform>>();
    Pose.Sampler->ToLocal(Shown, *Local);
    return Local;
}

// Bot: The frame and the next, which wraps to the start unless the clip holds its last frame.
void FFFXActorClipPlayer::PlaceFrame(float Frame)
{
    const int32 Length    = Pose.Clip.EndFrame - Pose.Clip.StartFrame;
    const bool  bHoldsEnd = Pose.Clip.HoldsLastFrame();

    float Offset = Frame - Pose.Clip.StartFrame;
    if (bHoldsEnd)
    {
        Offset = FMath::Clamp(Offset, 0.0f, float(Length - 1));
    }
    else
    {
        Offset = FMath::Fmod(Offset, float(Length));
        if (Offset < 0.0f) Offset += Length;
    }

    const int32 Whole = FMath::Min(FMath::FloorToInt32(Offset), Length - 1);

    Pose.FrameA     = Pose.Clip.StartFrame + Whole;
    Pose.FrameB     = Whole + 1 < Length ? Pose.FrameA + 1 : (bHoldsEnd ? Pose.FrameA : Pose.Clip.StartFrame);
    Pose.FrameAlpha = Offset - Whole;
}

void FFFXActorClipPlayer::Fail(const FString& Reason)
{
    if (Reason == LastFailure) return;
    LastFailure = Reason;
    UE_LOG(LogTemp, Error, TEXT("[actor-animation] holding pose: %s"), *Reason);
}
