#include "CharacterAnimation/SkeletonProfiles/FFXJointHumanoidLabeller.h"

#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidLabelWriter.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidShape.h"

namespace
{
    class FJointLabeller
    {
    public:
        FJointLabeller(const FFFXHumanoidShape& InShape, FFFXHumanoidLabelWriter& InWriter) : Shape(InShape), Writer(InWriter) {}

        bool Run()
        {
            int32 Pelvis = INDEX_NONE;
            if (!Writer.RootAndPelvis(Pelvis)) return false;

            TArray<int32> Halves = Shape.HeaviestFirst(Shape.Limbs(Shape.ChildrenOf(Pelvis)));
            if (!Writer.AtLeast(2, Halves.Num(), TEXT("pelvis limbs"))) return false;
            const bool bFirstIsUpper = Shape.Reach(Halves[0]) < Shape.Reach(Halves[1]);

            return SpineHeadAndArms(bFirstIsUpper ? Halves[0] : Halves[1])
                && HipsAndLegs(bFirstIsUpper ? Halves[1] : Halves[0]);
        }

    private:
        bool SpineHeadAndArms(int32 Upper)
        {
            const FFFXHumanoidShape::FWalk Spine = Shape.Walk(Upper, [](const TArray<int32>& Limbs) { return Limbs.Num() >= 3; });
            const TArray<int32> SpineJoints = Shape.JointsBeforeSplit(Spine.Path);
            if (SpineJoints.IsEmpty()) return Writer.Fail(TEXT("spine: no joints between the pelvis and the chest"));
            Writer.AddNumbered(TEXT("ffx_spine"), SpineJoints, TEXT(""));

            TArray<int32> ChestLimbs = Shape.Limbs(Spine.Branches);
            if (!Writer.AtLeast(3, ChestLimbs.Num(), TEXT("chest limbs"))) return false;

            int32 NeckRoot = ChestLimbs[0];
            for (int32 Limb : ChestLimbs) if (Shape.Reach(Limb) < Shape.Reach(NeckRoot)) NeckRoot = Limb;
            ChestLimbs.Remove(NeckRoot);
            const TArray<int32> Arms = Shape.HeaviestFirst(ChestLimbs);

            // Bot: The head is the last weighted joint before hair, braids or a collar split off.
            const FFFXHumanoidShape::FWalk Neck = Shape.Walk(NeckRoot, [](const TArray<int32>& Limbs) { return Limbs.Num() >= 2; });
            TArray<int32> NeckJoints = Neck.Path.FilterByPredicate([this](int32 Joint) { return Shape.IsWeighted(Joint); });
            if (!Writer.AtLeast(2, NeckJoints.Num(), TEXT("weighted neck and head joints"))) return false;
            const int32 Head = NeckJoints.Pop();
            Writer.AddNumbered(TEXT("ffx_neck"), NeckJoints, TEXT(""));
            Writer.Add(TEXT("ffx_head"), Head);

            int32 Left, Right;
            if (!Sided(Arms[0], Arms[1], TEXT("arms"), Left, Right)) return false;
            return Arm(Left, TEXT("_l")) && Arm(Right, TEXT("_r"));
        }

        bool Arm(int32 Root, const TCHAR* Side)
        {
            const FFFXHumanoidShape::FWalk Walk = Shape.Walk(Root, [this](const TArray<int32>& Limbs)
            {
                return Limbs.Num() >= 2 && Limbs.FindByPredicate([this](int32 Limb) { return Shape.Weight(Limb) > FFFXHumanoidLabelWriter::MaxFingerJoints; }) == nullptr;
            });

            const TArray<int32> Joints = Shape.JointsBeforeSplit(Walk.Path);
            if (!Writer.Expect(4, Joints.Num(), *FString::Printf(TEXT("%s arm joints"), Side))) return false;

            Writer.Add(FString(TEXT("ffx_clavicle")) + Side, Joints[0]);
            Writer.Add(FString(TEXT("ffx_upperarm")) + Side, Joints[1]);
            Writer.Add(FString(TEXT("ffx_lowerarm")) + Side, Joints[2]);
            Writer.Add(FString(TEXT("ffx_hand")) + Side, Joints[3]);
            return Writer.Fingers(Walk.Branches, Side);
        }

        bool HipsAndLegs(int32 Lower)
        {
            // Bot: The legs are the outermost limb on each side; dress panels and pouches are not both.
            const auto LegPair = [this](const TArray<int32>& Limbs, int32& Left, int32& Right)
            {
                Left = Right = INDEX_NONE;
                for (int32 Limb : Limbs)
                {
                    const double X = Shape.Position(Limb).X;
                    if (X > 0.0 && (Left == INDEX_NONE || X > Shape.Position(Left).X)) Left = Limb;
                    if (X < 0.0 && (Right == INDEX_NONE || X < Shape.Position(Right).X)) Right = Limb;
                }
                return Left != INDEX_NONE && Right != INDEX_NONE;
            };

            const FFFXHumanoidShape::FWalk Hips = Shape.Walk(Lower, [&LegPair](const TArray<int32>& Limbs) { int32 L, R; return LegPair(Limbs, L, R); });
            const TArray<int32> HipJoints = Shape.JointsBeforeSplit(Hips.Path);
            if (!Writer.Expect(1, HipJoints.Num(), TEXT("joints above the legs"))) return false;
            Writer.Add(TEXT("ffx_hips"), HipJoints[0]);
            Writer.Add(TEXT("ffx_leg_split"), Hips.Path.Last());

            int32 Left, Right;
            if (!LegPair(Shape.Limbs(Hips.Branches), Left, Right)) return Writer.Fail(TEXT("legs: no limb on each side of x = 0"));
            return Leg(Left, TEXT("_l")) && Leg(Right, TEXT("_r"));
        }

        bool Leg(int32 Root, const TCHAR* Side)
        {
            const FFFXHumanoidShape::FWalk Walk = Shape.Walk(Root, [](const TArray<int32>& Limbs) { return Limbs.Num() >= 2; });
            const TArray<int32> Joints = Shape.JointsAlong(Walk.Path);
            if (!Writer.Expect(4, Joints.Num(), *FString::Printf(TEXT("%s leg joints"), Side))) return false;

            Writer.Add(FString(TEXT("ffx_thigh")) + Side, Joints[0]);
            Writer.Add(FString(TEXT("ffx_calf")) + Side, Joints[1]);
            Writer.Add(FString(TEXT("ffx_foot")) + Side, Joints[2]);
            Writer.Add(FString(TEXT("ffx_ball")) + Side, Joints[3]);

            // Bot: Left is +x only for a body facing -z, which the toes show.
            if (Shape.Position(Joints[3]).Z >= Shape.Position(Joints[2]).Z)
            {
                return Writer.Fail(FString::Printf(TEXT("%s toe does not point -z; left/right by x sign would be mirrored"), Side));
            }
            return true;
        }

        bool Sided(int32 A, int32 B, const TCHAR* What, int32& Left, int32& Right)
        {
            Left  = Shape.Position(A).X >= Shape.Position(B).X ? A : B;
            Right = Left == A ? B : A;
            if (Shape.Position(Left).X > 0.0 && Shape.Position(Right).X < 0.0) return true;
            return Writer.Fail(FString::Printf(TEXT("%s: not one on each side of x = 0"), What));
        }

        const FFFXHumanoidShape& Shape;
        FFFXHumanoidLabelWriter& Writer;
    };
}

bool FFXJointHumanoidLabeller::Label(const FFFXHumanoidShape& Shape, FFFXHumanoidLabelWriter& Writer)
{
    return FJointLabeller(Shape, Writer).Run();
}
