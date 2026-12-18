#pragma once

#include "CoreMinimal.h"

class FFFXHumanoidShape;

// Bot: One labelling attempt's canonical labels (name -> FFX joint) and the reason it failed, with the
// parts every humanoid rig labels the same way.
class FFFXHumanoidLabelWriter
{
public:
    // Bot: Fingers are the first split on an arm where every branch is at most this many weighted joints,
    // and a finger has at most this many segments.
    static constexpr int32 MaxFingerJoints = 3;

    FFFXHumanoidLabelWriter(const FFFXHumanoidShape& InShape, TMap<FName, int32>& InLabels, FString& InError)
        : Shape(InShape), Labels(InLabels), Error(InError) {}

    void Add(const FString& Label, int32 Joint) { Labels.Add(FName(*Label), Joint); }
    void AddNumbered(const TCHAR* Prefix, const TArray<int32>& Joints, const TCHAR* Side);

    bool Expect(int32 Count, int32 Found, const TCHAR* What);
    bool AtLeast(int32 Count, int32 Found, const TCHAR* What);
    bool Fail(const FString& Reason);

    // Bot: ffx_root, the one root of the skinned body, and ffx_pelvis, the deepest joint above every
    // weighted joint, which carries hip height.
    bool RootAndPelvis(int32& OutPelvis);

    // Bot: ffx_neck_01, ffx_neck_02 and ffx_head from the weighted joints up the neck, the head's candidate last.
    void NeckAndHead(TArray<int32> WeightedUpNeck);

    // Bot: Three roots are a thumb, an index and one mitten for the other three (ffx_middle), as the party
    // binds them; five are a thumb to a pinky, the rest ordered by distance from the thumb. A finger is
    // labelled _01 at its first joint and _02 at its last, the two the rig's finger chains run between,
    // and _mid at one between, weighted or not; the thumb's are ffx_thumb_joint_, which the rig's ffx_thumb_ bones follow.
    bool Fingers(TArray<int32> Roots, const TCHAR* Side);

    const FFFXHumanoidShape& Shape;

private:
    // Bot: Of five, the root standing farthest from its nearest neighbour (holds for a hand bound rolled,
    // as Auron's coat arm is); of three, which space evenly, the most forward (-z).
    int32 FindThumb(const TArray<int32>& Roots) const;

    TMap<FName, int32>& Labels;
    FString& Error;
};
