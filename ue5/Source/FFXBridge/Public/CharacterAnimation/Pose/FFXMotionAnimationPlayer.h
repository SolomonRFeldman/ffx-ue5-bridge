#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/StrongObjectPtr.h"

class UAnimSequenceBase;
class USkeletalMesh;
struct FFFXActorClipPose;
struct FPoseContext;
struct FStreamableHandle;

enum class EFFXClipChange : uint8
{
    None,
    Started,
    // Bot: The new clip found the animation already there, as a motion's next clip does.
    CarriedOn,
};

// Bot: Plays the animation the listed mods give the motion FFX shows on one body, in place of FFX's clips. Chosen as each of
// them starts, and placed by how far into the motion FFX is, however many clips either side splits it into.
class FFFXMotionAnimationPlayer
{
public:
    // Bot: Game thread, once a frame. How FFX's clip changed since the last call, told once its animation has loaded.
    EFFXClipChange Follow(const FFFXActorClipPose& Shown, const USkeletalMesh& Mesh);

    // Bot: While the animation for FFX's new clip loads, the body is to hold the pose it shows.
    bool IsLoading() const { return Request.IsValid(); }

    bool IsPlaying() const { return Animation.IsValid(); }
    const UAnimSequenceBase* GetAnimation() const { return Animation.Get(); }

    // Bot: Any thread, while playing.
    void Evaluate(FPoseContext& Output) const;

private:
    const UAnimSequenceBase* Choose(const FFFXActorClipPose& Shown, const USkeletalMesh& Mesh);
    float SecondsFor(const FFFXActorClipPose& Shown) const;
    void Report(const FString& Problem);

    TStrongObjectPtr<const UAnimSequenceBase> Animation;
    TSoftObjectPtr<UAnimSequenceBase> Replacement;
    TSharedPtr<FStreamableHandle> Request;
    uint32 ClipVersion = 0;
    float  Seconds = 0.0f;
    TSet<FString> Reported;
};
