#include "CharacterAnimation/SkeletonProfiles/FFXChainHumanoidLabeller.h"

#include "Algo/StableSort.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidLabelWriter.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidShape.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSoftimageChains.h"

namespace
{
    class FChainLabeller
    {
    public:
        FChainLabeller(const FFFXHumanoidShape& InShape, const FFFXSoftimageChains& InChains, FFFXHumanoidLabelWriter& InWriter)
            : Shape(InShape), Chains(InChains), Writer(InWriter) {}

        bool Run()
        {
            int32 Pelvis = INDEX_NONE;
            if (!Writer.RootAndPelvis(Pelvis)) return false;

            const TArray<int32> Tops = Chains.Tops().FilterByPredicate([this](int32 Chain) { return Shape.Weight(Chains.Bones(Chain)[0]) > 0; });
            if (!Writer.AtLeast(2, Tops.Num(), TEXT("top chains"))) return false;

            // Bot: The upper body reaches highest (FFX is Y-down), the legs lowest.
            int32 Upper = Tops[0], Lower = Tops[0];
            for (int32 Chain : Tops)
            {
                if (Highest(Chain) < Highest(Upper)) Upper = Chain;
                if (Lowest(Chain) > Lowest(Lower)) Lower = Chain;
            }
            if (Upper == Lower) return Writer.Fail(TEXT("one chain holds both the head and the feet"));

            int32 Chest = INDEX_NONE;
            return Spine(Upper, Chest) && NeckAndArms(Chest) && HipsAndLegs(Lower);
        }

    private:
        double Highest(int32 Chain) const
        {
            double Y = TNumericLimits<double>::Max();
            for (int32 Joint : Chains.SubtreeJoints(Chain)) Y = FMath::Min(Y, Shape.Position(Joint).Y);
            return Y;
        }

        double Lowest(int32 Chain) const
        {
            double Y = TNumericLimits<double>::Lowest();
            for (int32 Joint : Chains.SubtreeJoints(Chain)) Y = FMath::Max(Y, Shape.Position(Joint).Y);
            return Y;
        }

        bool Spine(int32 Upper, int32& OutChest)
        {
            TArray<int32> Bones;
            for (int32 Chain = Upper;;)
            {
                Bones.Append(Chains.Bones(Chain));
                const TArray<int32> Above = Chains.Limbs(Chain);
                if (Above.Num() >= 3) { OutChest = Chain; break; }
                if (Above.Num() != 1) return Writer.Fail(FString::Printf(TEXT("spine: %d chains above a spine chain, expected 1 or the arms and neck"), Above.Num()));
                Chain = Above[0];
            }
            Writer.AddNumbered(TEXT("ffx_spine"), Shape.JointsAlong(Bones), TEXT(""));
            return true;
        }

        bool NeckAndArms(int32 Chest)
        {
            TArray<int32> Limbs = Chains.Limbs(Chest);
            int32 Neck = Limbs[0];
            for (int32 Limb : Limbs) if (FMath::Abs(Chains.StartX(Limb)) < FMath::Abs(Chains.StartX(Neck))) Neck = Limb;
            Limbs.Remove(Neck);
            Algo::StableSort(Limbs, [this](int32 A, int32 B) { return Shape.Weight(Chains.Bones(A)[0]) > Shape.Weight(Chains.Bones(B)[0]); });

            // Bot: A clavicle can start on the centreline; its end says which side it serves.
            if (Chains.End(Limbs[0]).X * Chains.End(Limbs[1]).X >= 0.0) return Writer.Fail(TEXT("arms: not one on each side of x = 0"));

            return NeckAndHead(Neck) && Arm(Limbs[0]) && Arm(Limbs[1]);
        }

        // Bot: The head is the last weighted joint before two weighted branches leave (hair, a ponytail) or
        // only tips remain (the head tip), so a heavier ponytail cannot lead the walk off the head.
        bool NeckAndHead(int32 Neck)
        {
            TSet<int32> TipBones;
            for (int32 Chain = 0; Chain < Chains.Num(); ++Chain) if (Chains.IsTip(Chain)) TipBones.Add(Chains.Bones(Chain)[0]);

            const auto OnlyTips = [this, &TipBones](int32 Start)
            {
                for (int32 Joint : Shape.WeightedInSubtree(Start)) if (!TipBones.Contains(Joint)) return false;
                return true;
            };

            TArray<int32> Path;
            for (int32 Joint = Chains.Chain(Neck).Root;;)
            {
                Path.Add(Joint);
                const TArray<int32> Branches = Shape.ChildrenOf(Joint).FilterByPredicate([this](int32 Child) { return Shape.Weight(Child) > 0; });
                if (Branches.Num() != 1 || OnlyTips(Branches[0])) break;
                Joint = Branches[0];
            }

            TArray<int32> Weighted = Path.FilterByPredicate([this](int32 Joint) { return Shape.IsWeighted(Joint); });
            if (Weighted.IsEmpty()) return Writer.Fail(TEXT("head: no weighted joint up the neck"));
            const int32 Head = Weighted.Pop();
            Writer.AddNumbered(TEXT("ffx_neck"), Weighted, TEXT(""));
            Writer.Add(TEXT("ffx_head"), Head);
            return true;
        }

        bool Arm(int32 Clavicle)
        {
            const TCHAR* Side = Chains.End(Clavicle).X > 0.0 ? TEXT("_l") : TEXT("_r");

            TArray<int32> Sequence = { Clavicle };
            for (int32 Chain = Clavicle; Sequence.Num() < 3;)
            {
                Chain = Chains.Continuing(Chain);
                if (Chain == INDEX_NONE) break;
                Sequence.Add(Chain);
            }
            TArray<int32> Joints;
            for (int32 Chain : Sequence) Joints.Append(Chains.Bones(Chain));
            const TArray<int32> Bones = Shape.JointsAlong(Joints);

            const TCHAR* Names[] = { TEXT("ffx_clavicle"), TEXT("ffx_upperarm"), TEXT("ffx_lowerarm"), TEXT("ffx_hand") };

            // Bot: Robed NPC arms end at the forearm; the hand follows its effector, or is padded without one.
            const bool bRobed = Bones.Num() == 3 && Sequence.Num() == 2 && Chains.Bones(Sequence[1]).Num() == 2 && Chains.Limbs(Sequence[1]).IsEmpty();
            if (bRobed)
            {
                for (int32 Index = 0; Index < 3; ++Index) Writer.Add(FString(Names[Index]) + Side, Bones[Index]);
                const int32 Wrist = Chains.Chain(Sequence[1]).Effector;
                if (Wrist != INDEX_NONE) Writer.Add(FString(Names[3]) + Side, Wrist);
                return true;
            }

            if (!Writer.Expect(4, Bones.Num(), *FString::Printf(TEXT("%s arm bones"), Side))) return false;
            for (int32 Index = 0; Index < 4; ++Index) Writer.Add(FString(Names[Index]) + Side, Bones[Index]);
            return Hand(Bones[3], Sequence.Last(), Side);
        }

        // Bot: Party fingers are plain joints under the hand chain's effector or the hand; c1xx fingers are
        // chains; an NPC hand ends in a mitten tip.
        bool Hand(int32 HandBone, int32 HandChain, const TCHAR* Side)
        {
            const int32 Wrist = Chains.Chain(HandChain).Effector;
            TArray<int32> Under = Shape.ChildrenOf(HandBone);
            if (Wrist != INDEX_NONE) Under.Append(Shape.ChildrenOf(Wrist));

            const TArray<int32> Plain = Under.FilterByPredicate([this, Wrist](int32 Joint)
            {
                return Shape.Weight(Joint) > 0 && !Chains.IsBone(Joint) && !Chains.IsRoot(Joint) && Joint != Wrist;
            });
            const TArray<int32> FingerChains = Under.FilterByPredicate([this, HandChain](int32 Joint)
            {
                return Chains.IsRoot(Joint) && !Chains.ChildrenOf(HandChain).ContainsByPredicate([this, Joint](int32 Chain) { return Chains.Chain(Chain).Root == Joint && Chains.IsTip(Chain); });
            });

            if (Plain.Num() == 3 || Plain.Num() == 5) return Writer.Fingers(Plain, Side);
            if (FingerChains.Num() == 3 || FingerChains.Num() == 5) return Writer.Fingers(FingerChains, Side);

            const TArray<int32> Tips = Chains.Tips(HandChain);
            if (Tips.IsEmpty()) return Writer.Fail(FString::Printf(TEXT("%s hand: %d finger joints, %d finger chains, no mitten"), Side, Plain.Num(), FingerChains.Num()));
            Writer.Add(FString(TEXT("ffx_mitten")) + Side, Chains.Bones(Tips[0])[0]);
            return true;
        }

        bool HipsAndLegs(int32 Lower)
        {
            TArray<int32> HipBones = Chains.Bones(Lower);
            TArray<int32> Legs = Chains.Limbs(Lower);
            while (Legs.Num() == 1)
            {
                HipBones.Append(Chains.Bones(Legs[0]));
                Legs = Chains.Limbs(Legs[0]);
            }

            // Bot: Legs are two-bone chains a foot or tip hangs from; coat panels and skirts are leaf chains.
            Legs = Legs.FilterByPredicate([this](int32 Chain) { return Chains.Bones(Chain).Num() == 2 && !Chains.ChildrenOf(Chain).IsEmpty(); });
            if (!Writer.AtLeast(2, Legs.Num(), TEXT("leg chains"))) return false;

            int32 Left = Legs[0], Right = Legs[0];
            for (int32 Chain : Legs)
            {
                if (Chains.StartX(Chain) > Chains.StartX(Left)) Left = Chain;
                if (Chains.StartX(Chain) < Chains.StartX(Right)) Right = Chain;
            }
            if (!(Chains.StartX(Left) > 0.0 && Chains.StartX(Right) < 0.0)) return Writer.Fail(TEXT("legs: not one on each side of x = 0"));

            const int32 Split = Shape.CommonAncestor(Chains.Chain(Left).Root, Chains.Chain(Right).Root);
            const TArray<int32> Hips = Shape.JointsAlong(HipBones.FilterByPredicate([this, Split](int32 Joint) { return Shape.IsAncestor(Joint, Split); }));
            if (Hips.IsEmpty()) return Writer.Fail(TEXT("hips: no bone above the legs"));
            Writer.Add(TEXT("ffx_hips"), Hips.Last());
            Writer.Add(TEXT("ffx_leg_split"), Split);

            return Leg(Left, TEXT("_l")) && Leg(Right, TEXT("_r"));
        }

        bool Leg(int32 Thigh, const TCHAR* Side)
        {
            const TArray<int32> FootChains = Chains.Limbs(Thigh);
            int32 Foot = INDEX_NONE, Toe = INDEX_NONE;
            if (!FootChains.IsEmpty())
            {
                const TArray<int32>& FootBones = Chains.Bones(FootChains[0]);
                const TArray<int32> FootTips = Chains.Tips(FootChains[0]);
                Foot = FootBones[0];
                Toe  = FootBones.Num() > 1 ? FootBones[1] : FootTips.IsEmpty() ? INDEX_NONE : Chains.Bones(FootTips[0])[0];
            }
            else if (!Chains.Tips(Thigh).IsEmpty())
            {
                // Bot: With no foot chain the tip at the ankle is the foot.
                Foot = Chains.Bones(Chains.Tips(Thigh)[0])[0];
            }
            else return Writer.Fail(FString::Printf(TEXT("%s leg: no foot chain or tip"), Side));

            // Bot: Left is +x only for a body facing -z, which the toe or the foot chain's effector shows.
            const int32 Ahead = Toe != INDEX_NONE ? Toe : FootChains.IsEmpty() ? INDEX_NONE : Chains.Chain(FootChains[0]).Effector;
            if (Ahead != INDEX_NONE && Shape.Position(Ahead).Z >= Shape.Position(Foot).Z)
            {
                return Writer.Fail(FString::Printf(TEXT("%s toe does not point -z; left/right by x sign would be mirrored"), Side));
            }

            Writer.Add(FString(TEXT("ffx_thigh")) + Side, Chains.Bones(Thigh)[0]);
            Writer.Add(FString(TEXT("ffx_calf")) + Side, Chains.Bones(Thigh)[1]);
            Writer.Add(FString(TEXT("ffx_foot")) + Side, Foot);
            if (Toe != INDEX_NONE) Writer.Add(FString(TEXT("ffx_ball")) + Side, Toe);
            return true;
        }

        const FFFXHumanoidShape& Shape;
        const FFFXSoftimageChains& Chains;
        FFFXHumanoidLabelWriter& Writer;
    };
}

bool FFXChainHumanoidLabeller::Label(const FFFXHumanoidShape& Shape, const FFFXSoftimageChains& Chains, FFFXHumanoidLabelWriter& Writer)
{
    return FChainLabeller(Shape, Chains, Writer).Run();
}
