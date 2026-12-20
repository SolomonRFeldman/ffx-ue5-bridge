#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidLabelWriter.h"

#include "Algo/StableSort.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidShape.h"

void FFFXHumanoidLabelWriter::AddNumbered(const TCHAR* Prefix, const TArray<int32>& Joints, const TCHAR* Side)
{
    for (int32 Index = 0; Index < Joints.Num(); ++Index)
    {
        Add(FString::Printf(TEXT("%s_%02d%s"), Prefix, Index + 1, Side), Joints[Index]);
    }
}

void FFFXHumanoidLabelWriter::NeckAndHead(TArray<int32> WeightedUpNeck)
{
    int32 Head = WeightedUpNeck.Pop();
    // Bot: A close-up model hangs its face off a frame fixed to the head pivot, turned only by swapping
    // axes; the pivot, at the top of the neck, is the head the MetaHuman's head bone follows.
    if (Shape.SwapsAxes(Head) && !WeightedUpNeck.IsEmpty() && WeightedUpNeck.Last() == Shape.Parent(Head)) Head = WeightedUpNeck.Pop();

    // Bot: IK_FFX_Humanoid's neck runs ffx_neck_01 to ffx_neck_02, as the MetaHuman's does; joints between keep their FFX names.
    if (WeightedUpNeck.Num() > 0) Add(TEXT("ffx_neck_01"), WeightedUpNeck[0]);
    if (WeightedUpNeck.Num() > 1) Add(TEXT("ffx_neck_02"), WeightedUpNeck.Last());
    Add(TEXT("ffx_head"), Head);
}

bool FFFXHumanoidLabelWriter::Expect(int32 Count, int32 Found, const TCHAR* What)
{
    return Found == Count || Fail(FString::Printf(TEXT("%s: expected %d, found %d"), What, Count, Found));
}

bool FFFXHumanoidLabelWriter::AtLeast(int32 Count, int32 Found, const TCHAR* What)
{
    return Found >= Count || Fail(FString::Printf(TEXT("%s: expected at least %d, found %d"), What, Count, Found));
}

bool FFFXHumanoidLabelWriter::Fail(const FString& Reason)
{
    Error = Reason;
    return false;
}

bool FFFXHumanoidLabelWriter::RootAndPelvis(int32& OutPelvis)
{
    int32 Root = INDEX_NONE, RootCount = 0;
    for (int32 Joint = 0; Joint < Shape.Num(); ++Joint)
    {
        if (Shape.IsInBody(Joint) && Shape.Parent(Joint) == INDEX_NONE) { Root = Joint; ++RootCount; }
    }
    if (!Expect(1, RootCount, TEXT("root joints"))) return false;
    Add(TEXT("ffx_root"), Root);

    const int32 Total = Shape.TotalWeighted();
    if (Total == 0) return Fail(TEXT("no joint carries skin weights"));

    OutPelvis = INDEX_NONE;
    for (int32 Joint = 0; Joint < Shape.Num(); ++Joint)
    {
        if (Shape.Weight(Joint) == Total && (OutPelvis == INDEX_NONE || Shape.Depth(Joint) > Shape.Depth(OutPelvis))) OutPelvis = Joint;
    }
    Add(TEXT("ffx_pelvis"), OutPelvis);
    return true;
}

bool FFFXHumanoidLabelWriter::Fingers(TArray<int32> Roots, const TCHAR* Side)
{
    if (Roots.Num() != 3 && Roots.Num() != 5) return Fail(FString::Printf(TEXT("%s fingers: expected 3 or 5, found %d"), Side, Roots.Num()));

    const int32 Thumb = FindThumb(Roots);
    Roots.Remove(Thumb);

    const auto ToThumb = [this, Thumb](int32 Root) { return FVector::Dist(Shape.Position(Root), Shape.Position(Thumb)); };
    Algo::StableSort(Roots, [&ToThumb](int32 A, int32 B) { return ToThumb(A) < ToThumb(B); });
    Roots.Insert(Thumb, 0);

    const TCHAR* Names[] = { TEXT("ffx_thumb_joint"), TEXT("ffx_index"), TEXT("ffx_middle"), TEXT("ffx_ring"), TEXT("ffx_pinky") };
    for (int32 Finger = 0; Finger < Roots.Num(); ++Finger)
    {
        const TArray<int32> Joints = Shape.JointsDownFrom(Roots[Finger]);
        if (Shape.ChildrenOf(Joints.Last()).Num() > 1) return Fail(FString::Printf(TEXT("%s%s branches"), Names[Finger], Side));
        if (Joints.Num() > MaxFingerJoints) return Fail(FString::Printf(TEXT("%s%s: %d segments"), Names[Finger], Side, Joints.Num()));
        const auto Label = [&](const TCHAR* Segment, int32 Joint) { Add(FString::Printf(TEXT("%s_%s%s"), Names[Finger], Segment, Side), Joint); };
        Label(TEXT("01"), Joints[0]);
        if (Joints.Num() > 2) Label(TEXT("mid"), Joints[1]);
        if (Joints.Num() > 1) Label(TEXT("02"), Joints.Last());
    }
    return true;
}

int32 FFFXHumanoidLabelWriter::FindThumb(const TArray<int32>& Roots) const
{
    int32 Thumb = Roots[0];
    if (Roots.Num() == 3)
    {
        for (int32 Root : Roots) if (Shape.Position(Root).Z < Shape.Position(Thumb).Z) Thumb = Root;
        return Thumb;
    }

    const auto Gap = [this, &Roots](int32 Root)
    {
        double Nearest = TNumericLimits<double>::Max();
        for (int32 Other : Roots) if (Other != Root) Nearest = FMath::Min(Nearest, FVector::Dist(Shape.Position(Root), Shape.Position(Other)));
        return Nearest;
    };
    for (int32 Root : Roots) if (Gap(Root) > Gap(Thumb)) Thumb = Root;
    return Thumb;
}
