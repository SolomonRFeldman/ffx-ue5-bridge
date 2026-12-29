#include "ActorReplacement/FFXHandsOnBodies.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "ActorReplacement/FFXPalmFit.h"
#include "ActorReplacement/FFXPartyHolds.h"
#include "Animation/AnimInstance.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "CharacterAnimation/Motion/FFXActorClipPlayer.h"
#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidLabels.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXPlayerSubsystem.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "UObject/ObjectKey.h"

namespace
{
    // Bot: How near a body's pelvis, and then one of its limbs, a stand-in's palm has to be before FFX's pose is worked out
    // to look for a touch, in centimetres: a touch starts within 28 of a limb, and a stand-in built like its FFX character
    // shows its palm near FFX's.
    constexpr double NearBody = 150.0;
    constexpr double NearLimb = 50.0;

    // Bot: From the middle of a palm to the skin it touches, clothes included, in centimetres.
    constexpr double PalmThickness = 3.2;

    // Bot: How far a fingertip's joint may press into a body's collision shapes, in centimetres.
    constexpr double FingertipPress = 1.0;

    // Bot: How much farther than its palm a hand's fingertips may lift it, in centimetres: fingers wrapped around a limb
    // would lift it off.
    constexpr double FingertipLift = 3.0;

    // Bot: How far past a limb's touch distance FFX's palm still draws the hand, in centimetres: short, so a hand passing by is
    // left alone. A nudge longer than two thirds of it moves the hand backwards against FFX's as it fades.
    constexpr double FadeDistance = 10.0;

    // Bot: A bone-to-bone line inside a body, by the humanoid profile's names and Epic's. A palm within TouchDistance of it,
    // in centimetres, is on the limb: 5 more than the limb is thick on FFX's party.
    struct FLimb
    {
        FName FfxFrom;
        FName FfxTo;
        FName MeshFrom;
        FName MeshTo;
        double TouchDistance = 0.0;
        // Bot: The arm a touch moves it with, if any.
        const FFXGripBones::FArm* Arm = nullptr;
    };

    const TArray<FLimb>& BodyLimbs()
    {
        static const TArray<FLimb> All = []
        {
            TArray<FLimb> Out = {
                { TEXT("ffx_spine_01"), TEXT("ffx_neck_01"), TEXT("spine_01"), TEXT("neck_01"), 18.0 },
                { TEXT("ffx_neck_01"),  TEXT("ffx_head"),    TEXT("neck_01"),  TEXT("head"),    18.0 },
            };
            struct FPair { const TCHAR* From; const TCHAR* To; double TouchDistance; bool bArm; };
            const FPair Pairs[] = {
                { TEXT("clavicle"), TEXT("upperarm"),  13.0, false }, { TEXT("upperarm"), TEXT("lowerarm"), 11.0, true  },
                { TEXT("lowerarm"), TEXT("hand"),      9.0,  true  }, { TEXT("hand"),     TEXT("middle_01"), 8.0, true  },
                { TEXT("thigh"),    TEXT("calf"),      15.5, false }, { TEXT("calf"),     TEXT("foot"),     13.0, false } };
            for (const FFXGripBones::FArm* Arm : { &FFXGripBones::OffArm(), &FFXGripBones::WeaponArm() })
            {
                for (const FPair& Pair : Pairs)
                {
                    const FString From = FString::Printf(TEXT("%s_%s"), Pair.From, Arm->Side);
                    const FString To   = FString::Printf(TEXT("%s_%s"), Pair.To, Arm->Side);
                    Out.Add({ FName(TEXT("ffx_") + From), FName(TEXT("ffx_") + To), FName(From), FName(To), Pair.TouchDistance, Pair.bArm ? Arm : nullptr });
                }
            }
            return Out;
        }();
        return All;
    }

    // Bot: How squarely FFX's palm faces a limb, from -1 with its back to it to 1, as it starts to touch it and as it does.
    constexpr double FacingFrom = -0.4;
    constexpr double FacingFully = 0.2;

    struct FPalmJoints
    {
        int32 Wrist = INDEX_NONE;
        int32 Index = INDEX_NONE;
        int32 Outer = INDEX_NONE;
    };

    struct FPalm
    {
        FVector Middle = FVector::ZeroVector;
        // Bot: Out of the back of the hand.
        FVector Back = FVector::UpVector;
        FQuat Facing = FQuat::Identity;
    };

    // Bot: The joints of one model's skeleton a touch is measured by, its limbs in BodyLimbs' order, as the humanoid profile
    // labels them.
    struct FBodyJoints
    {
        TWeakPtr<const FFFXMotionClipLibrary> Source;
        bool bHumanoid = false;
        int32 Pelvis = INDEX_NONE;
        TArray<TPair<int32, int32>> Limbs;
        FPalmJoints Left;
        FPalmJoints Right;
        // Bot: What to pose to place its pelvis, and to place all of the above: those joints and their parents, parents first.
        TArray<int32> ToPelvis;
        TArray<int32> ToLimbs;

        explicit FBodyJoints(const TSharedRef<FFFXMotionClipLibrary>& Library)
            : Source(Library)
        {
            TMap<FName, int32> Labels;
            FString NotHumanoid;
            bHumanoid = FFFXHumanoidLabels::Label(Library->GetModel().Joints, Labels, NotHumanoid);
            if (!bHumanoid) return;

            Pelvis = JointOf(Labels, TEXT("ffx_pelvis"));
            for (const FLimb& Limb : BodyLimbs()) Limbs.Emplace(JointOf(Labels, Limb.FfxFrom), JointOf(Labels, Limb.FfxTo));
            Left  = Palm(Labels, TEXT("l"));
            Right = Palm(Labels, TEXT("r"));

            const TArray<FFFXSkeletonJoint>& Joints = Library->GetModel().Joints;
            AddWithParents(Joints, Pelvis, ToPelvis);
            for (const TPair<int32, int32>& Limb : Limbs)
            {
                AddWithParents(Joints, Limb.Key, ToLimbs);
                AddWithParents(Joints, Limb.Value, ToLimbs);
            }
            for (const FPalmJoints& Hand : { Left, Right })
            {
                for (const int32 Joint : { Hand.Wrist, Hand.Index, Hand.Outer }) AddWithParents(Joints, Joint, ToLimbs);
            }
        }

    private:
        static void AddWithParents(const TArray<FFFXSkeletonJoint>& Joints, int32 Joint, TArray<int32>& Out)
        {
            if (Joint == INDEX_NONE || Out.Contains(Joint)) return;
            AddWithParents(Joints, Joints[Joint].ParentIndex, Out);
            Out.Add(Joint);
        }

        // Bot: A body without a neck joint has its head there, and a hand with one block of fingers ends in that. Such a
        // hand has no second knuckle to tell its palm by, so it is touched but touches nothing.
        static int32 JointOf(const TMap<FName, int32>& Labels, const FName Bone)
        {
            if (const int32* Joint = Labels.Find(Bone)) return *Joint;
            const FString Name = Bone.ToString();
            const FString Side = Name.Right(2);
            const FString Stand = Name == TEXT("ffx_neck_01") ? TEXT("ffx_head")
                : Name.StartsWith(TEXT("ffx_middle")) ? TEXT("ffx_mitten") + Side : FString();
            const int32* Joint = Stand.IsEmpty() ? nullptr : Labels.Find(FName(Stand));
            return Joint ? *Joint : INDEX_NONE;
        }

        static FPalmJoints Palm(const TMap<FName, int32>& Labels, const TCHAR* Side)
        {
            const auto Named = [&](const TCHAR* Bone) { return JointOf(Labels, FName(FString::Printf(TEXT("ffx_%s_%s"), Bone, Side))); };
            const int32 Pinky = Named(TEXT("pinky_01"));
            return { Named(TEXT("hand")), Named(TEXT("index_01")), Pinky != INDEX_NONE ? Pinky : Named(TEXT("middle_01")) };
        }
    };

    // Bot: How much something draws, or is drawn by, each of a body's arms, from 0 to 1.
    struct FArmDraws
    {
        double Left = 0.0;
        double Right = 0.0;

        double& Of(const FFXGripBones::FArm& Arm) { return &Arm == &FFXGripBones::OffArm() ? Left : Right; }
        double Of(const FFXGripBones::FArm& Arm) const { return &Arm == &FFXGripBones::OffArm() ? Left : Right; }
    };

    // Bot: One of a stand-in's hands a frame ago: its arm before the touch, and what drew it.
    struct FHandTouch
    {
        TOptional<FFFXArmPose> Untouched;
        int32 OnSlot = INDEX_NONE;
        FArmDraws DrawnBy;

        double DrawnByHand(int32 Slot, const FFXGripBones::FArm& Arm) const { return Slot == OnSlot ? DrawnBy.Of(Arm) : 0.0; }
    };

    struct FHandTouches
    {
        uint64 Frame = 0;
        FHandTouch Left;
        FHandTouch Right;
    };

    // Bot: A drawn FFX actor and, once sampled, its joints in the world; only a humanoid samples.
    struct FBody
    {
        const UFFXActor* FfxActor = nullptr;
        // Bot: Its stand-in's; none where FFX draws the body itself, or the stand-in lacks Epic's limbs.
        const USkeletalMeshComponent* Mesh = nullptr;
        FHandTouches Hands;
        FTransform Placement;
        // Bot: Its pelvis, which a scripted clip carries far from its FFX actor's spot.
        TOptional<FVector> Middle;
        // Bot: Only those FBodyJoints::ToLimbs poses.
        TArray<FVector> Joints;
        // Bot: Its mesh's bones for BodyLimbs, in order, and where they are.
        TConstArrayView<TPair<int32, int32>> MeshLimbs;
        TArray<TPair<FVector, FVector>, TInlineAllocator<16>> ShownLimbs;
        TSharedPtr<const FBodyJoints> Names;
        bool bSampled = false;

        bool Has(int32 Joint) const { return Joints.IsValidIndex(Joint); }

        FArmDraws DrawnByHand(int32 Slot, const FFXGripBones::FArm& Arm) const
        {
            return { Hands.Left.DrawnByHand(Slot, Arm), Hands.Right.DrawnByHand(Slot, Arm) };
        }

        // Bot: Whether a palm is near enough for FFX's to be touching it. Its middle is found first.
        bool IsNear(const FVector& Palm)
        {
            if (FVector::DistSquared(Palm, *Middle) > FMath::Square(NearBody)) return false;
            if (!Mesh) return true;

            if (ShownLimbs.IsEmpty())
            {
                for (const auto& [From, To] : MeshLimbs) ShownLimbs.Emplace(Mesh->GetBoneTransform(From).GetLocation(), Mesh->GetBoneTransform(To).GetLocation());
            }
            return ShownLimbs.ContainsByPredicate([&Palm](const TPair<FVector, FVector>& Limb)
                { return FMath::PointDistToSegmentSquared(Palm, Limb.Key, Limb.Value) < FMath::Square(NearLimb); });
        }

        // Bot: Where its stand-in shows a bone, an arm going back, as much as Draws says, to where it was before its own touch.
        FTransform BoneTransform(int32 Bone, const FArmDraws& Draws) const
        {
            const FReferenceSkeleton& Skeleton = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
            FTransform Shown = Mesh->GetBoneTransform(Bone);
            for (const FFXGripBones::FArm* Arm : { &FFXGripBones::OffArm(), &FFXGripBones::WeaponArm() })
            {
                const double Draw = Draws.Of(*Arm);
                const TOptional<FFFXArmPose>& Untouched = Arm == &FFXGripBones::OffArm() ? Hands.Left.Untouched : Hands.Right.Untouched;
                if (Draw <= 0.0 || !Untouched) continue;

                for (int32 At = Bone; At != INDEX_NONE; At = Skeleton.GetParentIndex(At))
                {
                    const FName Name = Skeleton.GetBoneName(At);
                    const FTransform* Was = Name == Arm->Hand ? &Untouched->Hand : Name == Arm->LowerArm ? &Untouched->Lower : Name == Arm->UpperArm ? &Untouched->Upper : nullptr;
                    if (!Was) continue;
                    const FTransform OnArm = Shown.GetRelativeTransform(Mesh->GetBoneTransform(At));
                    Shown.BlendWith(OnArm * *Was * Mesh->GetComponentTransform(), float(Draw));
                    return Shown;
                }
            }
            return Shown;
        }

        bool FindPalm(const FPalmJoints& Palm, bool bRight, FPalm& Out) const
        {
            if (!Has(Palm.Wrist) || !Has(Palm.Index) || !Has(Palm.Outer)) return false;
            const FVector Wrist = Joints[Palm.Wrist], Index = Joints[Palm.Index], Outer = Joints[Palm.Outer];
            const FVector Knuckles = (Index + Outer) * 0.5;
            Out.Middle = (Wrist + Knuckles) * 0.5;
            Out.Facing = FRotationMatrix::MakeFromXY(Knuckles - Wrist, Outer - Index).ToQuat();
            Out.Back = FVector::CrossProduct(Knuckles - Wrist, Outer - Index).GetSafeNormal() * (bRight ? 1.0 : -1.0);
            return true;
        }
    };

    // Bot: Every drawn character's body this frame, found once and shared by every hand. Game thread.
    class FBodiesThisFrame
    {
    public:
        static FBodiesThisFrame& Get(const UFFXActorSubsystem& Actors, UFFXActorPoses& Poses)
        {
            static FBodiesThisFrame Shared;
            if (Shared.Frame != GFrameCounter || Shared.Actors != &Actors) Shared.Refresh(Actors, Poses);
            return Shared;
        }

        TArray<FBody>& GetBodies() { return Bodies; }

        void Keep(const USkeletalMeshComponent& Mesh, const FHandTouches& Hands) { HandsByMesh.Add(&Mesh, Hands); }

        bool FindMiddle(FBody& Body)
        {
            if (Body.Middle) return true;
            if (Body.Mesh)
            {
                Body.Middle = Body.Mesh->GetBoneLocation(TEXT("pelvis"));
                return true;
            }

            const TSharedPtr<const FBodyJoints> Names = HumanoidJoints(Body.FfxActor->GetModelId());
            if (!Names || !SamplePose(Body, Names->ToPelvis)) return false;
            Body.Middle = Body.Placement.TransformPosition(Pose[Names->Pelvis]);
            return true;
        }

        bool Sample(FBody& Body)
        {
            if (Body.bSampled) return Body.Names.IsValid();
            Body.bSampled = true;
            Body.Names = HumanoidJoints(Body.FfxActor->GetModelId());

            if (Body.Names && !SamplePose(Body, Body.Names->ToLimbs)) Body.Names.Reset();
            if (!Body.Names) return false;

            Body.Joints.SetNumZeroed(Pose.Num());
            for (const int32 Joint : Body.Names->ToLimbs) Body.Joints[Joint] = Body.Placement.TransformPosition(Pose[Joint]);
            return true;
        }

    private:
        bool SamplePose(const FBody& Body, const TArray<int32>& Joints)
        {
            FFFXActorClipPose Playing;
            if (!Poses->TryGetClipPose(*Body.FfxActor, Playing)) return false;
            Playing.SampleJointPositions(Pose, Joints);
            return true;
        }

        TSharedPtr<const FBodyJoints> HumanoidJoints(uint16 ModelId)
        {
            const TSharedPtr<FFFXMotionClipLibrary> Library = Poses->GetMotionLibrary(ModelId);
            if (!Library) return nullptr;
            TSharedPtr<const FBodyJoints>& Names = NamesByModel.FindOrAdd(ModelId);
            if (!Names || Names->Source.Pin() != Library) Names = MakeShared<FBodyJoints>(Library.ToSharedRef());
            return Names->bHumanoid ? Names : nullptr;
        }

        void Refresh(const UFFXActorSubsystem& InActors, UFFXActorPoses& InPoses)
        {
            Frame = GFrameCounter;
            Actors = &InActors;
            Poses = &InPoses;
            Bodies.Reset();
            for (auto Hands = HandsByMesh.CreateIterator(); Hands; ++Hands)
            {
                if (Hands->Value.Frame + 1 < Frame) Hands.RemoveCurrent();
            }

            TSet<const UFFXActor*> OnStandIns;
            for (const AActor* Actor : Actors->GetAllStandIns())
            {
                const UFFXActor* FfxActor = Actors->GetActorOf(Actor);
                const USkeletalMeshComponent* Mesh = OnStandIns.Contains(FfxActor) ? nullptr : MeshWithLimbs(*Actor);
                if (!Mesh || !AddDrawn(*FfxActor, Mesh)) continue;
                OnStandIns.Add(FfxActor);
                Bodies.Last().MeshLimbs = LimbsOf(*Mesh->GetSkeletalMeshAsset());
                if (const FHandTouches* Hands = HandsByMesh.Find(Mesh)) Bodies.Last().Hands = *Hands;
            }
            for (const UFFXActor* FfxActor : Actors->GetActors())
            {
                if (!OnStandIns.Contains(FfxActor)) AddDrawn(*FfxActor, nullptr);
            }
        }

        bool AddDrawn(const UFFXActor& FfxActor, const USkeletalMeshComponent* Mesh)
        {
            if (!FfxActor.IsVisible()) return false;
            FBody& Body = Bodies.AddDefaulted_GetRef();
            Body.FfxActor  = &FfxActor;
            Body.Mesh      = Mesh;
            Body.Placement = FfxActor.GetTransform();
            return true;
        }

        // Bot: The mesh that shows an actor's body: not its face, nor clothes that copy the body's pose.
        const USkeletalMeshComponent* MeshWithLimbs(const AActor& Actor)
        {
            TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Actor);
            for (const USkeletalMeshComponent* Mesh : Meshes)
            {
                const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
                if (Asset && Mesh->IsVisible() && !Mesh->LeaderPoseComponent.IsValid() && !LimbsOf(*Asset).IsEmpty()) return Mesh;
            }
            return nullptr;
        }

        // Bot: The bones of BodyLimbs on a mesh, in order; none unless it has them all.
        TConstArrayView<TPair<int32, int32>> LimbsOf(const USkeletalMesh& Asset)
        {
            if (const TArray<TPair<int32, int32>>* Known = LimbsByAsset.Find(&Asset)) return *Known;
            const FReferenceSkeleton& Skeleton = Asset.GetRefSkeleton();
            TArray<TPair<int32, int32>> Limbs;
            for (const FLimb& Limb : BodyLimbs()) Limbs.Emplace(Skeleton.FindBoneIndex(Limb.MeshFrom), Skeleton.FindBoneIndex(Limb.MeshTo));
            const bool bLacks = Limbs.ContainsByPredicate([](const TPair<int32, int32>& Limb) { return Limb.Key == INDEX_NONE || Limb.Value == INDEX_NONE; });
            if (bLacks || Skeleton.FindBoneIndex(TEXT("pelvis")) == INDEX_NONE) Limbs.Reset();
            return LimbsByAsset.Add(&Asset, MoveTemp(Limbs));
        }

        uint64 Frame = 0;
        const UFFXActorSubsystem* Actors = nullptr;
        UFFXActorPoses* Poses = nullptr;
        TArray<FBody> Bodies;
        TArray<FVector> Pose;
        TMap<uint16, TSharedPtr<const FBodyJoints>> NamesByModel;
        TMap<TObjectKey<USkeletalMesh>, TArray<TPair<int32, int32>>> LimbsByAsset;
        TMap<TObjectKey<USkeletalMeshComponent>, FHandTouches> HandsByMesh;
    };

    // Bot: A body's collision shapes within a distance of a point, its arms as FBody::BoneTransform has them.
    class FShapesNear
    {
    public:
        FShapesNear(const FBody& Body, const FArmDraws& Draws, const FVector& Point, double InWithin)
            : Within(InWithin)
        {
            const UPhysicsAsset* Asset = Body.Mesh->GetPhysicsAsset();
            if (!Asset) return;
            for (const USkeletalBodySetup* Shape : Asset->SkeletalBodySetups)
            {
                const int32 Bone = Shape ? Body.Mesh->GetBoneIndex(Shape->BoneName) : INDEX_NONE;
                if (Bone == INDEX_NONE) continue;
                const FTransform BoneTransform = Body.BoneTransform(Bone, Draws);
                if (Shape->GetShortestDistanceToPoint(Point, BoneTransform) < Within) Shapes.Emplace(Shape, BoneTransform);
            }
        }

        double GapTo(const FVector& Point) const
        {
            double Gap = Within;
            for (const auto& [Shape, BoneTransform] : Shapes) Gap = FMath::Min(Gap, double(Shape->GetShortestDistanceToPoint(Point, BoneTransform)));
            return Gap;
        }

    private:
        double Within;
        TArray<TPair<const UBodySetup*, FTransform>, TInlineAllocator<32>> Shapes;
    };

    // Bot: A hand's last finger joints, from the middle of its palm.
    using FFingertips = TArray<FVector, TInlineAllocator<3>>;

    // Bot: How far from Spot, along Outward, a palm's ball and then its fingertips first clear the body's collision shapes:
    // searched from the spot out, so a limb beyond it never draws the palm onto itself.
    double ClearanceAt(const FBody& Body, const FArmDraws& Draws, const FVector& Spot, const FFingertips& Fingertips, const FVector& Outward)
    {
        constexpr double Farthest = FFFXTouchTarget::MaxNudge;

        double HandReach = PalmThickness;
        for (const FVector& Fingertip : Fingertips) HandReach = FMath::Max(HandReach, Fingertip.Size());
        const FShapesNear Shapes(Body, Draws, Spot, Farthest + HandReach);

        const auto FirstClear = [](double From, double To, const auto& IsClear)
        {
            constexpr double Step = 1.0;
            constexpr int32 Halvings = 4;
            if (IsClear(From)) return From;

            double Clear = FMath::Min(From + Step, To);
            while (Clear < To && !IsClear(Clear)) Clear = FMath::Min(Clear + Step, To);
            double Inside = FMath::Max(Clear - Step, From);
            for (int32 Halving = 0; Halving < Halvings; ++Halving)
            {
                const double Middle = (Inside + Clear) * 0.5;
                (IsClear(Middle) ? Clear : Inside) = Middle;
            }
            return Clear;
        };
        const double Palm = FirstClear(0.0, Farthest, [&](double Along) { return Shapes.GapTo(Spot + Outward * Along) >= PalmThickness; });
        return FirstClear(Palm, FMath::Min(Palm + FingertipLift, Farthest), [&](double Along)
        {
            const FVector Lifted = Spot + Outward * (Along + FingertipPress);
            return !Fingertips.ContainsByPredicate([&](const FVector& Fingertip) { return Shapes.GapTo(Lifted + Fingertip) <= 0.0; });
        });
    }

    // Bot: Where one palm goes, gathered over every limb near FFX's.
    struct FReach
    {
        int32 Slot = INDEX_NONE;
        const FFXGripBones::FArm* Arm = nullptr;

        // Bot: Past the limb's touch distance, so below 0 on the limb.
        double Nearest = FadeDistance;
        double Weight = 0.0;
        FVector WeightedSpot = FVector::ZeroVector;
        double WeightedShare = 0.0;
        FVector PalmBack = FVector::UpVector;
        FQuat PalmFacing = FQuat::Identity;
        const FBody* NearestBody = nullptr;
        // Bot: Of the nearest body: how much the hand draws its arms, and the weight its arms draw the hand with.
        FArmDraws NearestDraws;
        FArmDraws NearestArms;

        void Add(const FPalm& Palm, const FBody& Other)
        {
            const FVector FfxPalm = Palm.Middle;
            PalmBack = Palm.Back;
            PalmFacing = Palm.Facing;
            const FArmDraws Draws = Other.DrawnByHand(Slot, *Arm);
            FArmDraws Arms;
            bool bNearest = false;
            for (int32 Index = 0; Index < Other.Names->Limbs.Num(); ++Index)
            {
                const TPair<int32, int32>& Limb = Other.Names->Limbs[Index];
                if (!Other.Has(Limb.Key) || !Other.Has(Limb.Value)) continue;

                const FVector From = Other.Joints[Limb.Key], To = Other.Joints[Limb.Value];
                const FVector On = FMath::ClosestPointOnSegment(FfxPalm, From, To);
                const FLimb& Names = BodyLimbs()[Index];
                const double Gap = FVector::Dist(FfxPalm, On);
                if (Gap >= Names.TouchDistance + FadeDistance) continue;

                // Bot: The less the palm faces a limb, the farther it counts as.
                const double Facing   = (FfxPalm - On).GetSafeNormal() | Palm.Back;
                const double Distance = FMath::Lerp(FadeDistance, Gap - Names.TouchDistance, FMath::SmoothStep(FacingFrom, FacingFully, Facing));
                if (Distance >= FadeDistance) continue;

                FVector OnMesh = On;
                const FFXGripBones::FArm* OnArm = nullptr;
                if (Other.Mesh)
                {
                    const double Length = FVector::Dist(From, To);
                    const double Along  = Length > UE_KINDA_SMALL_NUMBER ? FVector::Dist(From, On) / Length : 0.0;
                    const TPair<int32, int32>& OnBones = Other.MeshLimbs[Index];
                    OnMesh = FMath::Lerp(Other.BoneTransform(OnBones.Key, Draws).GetLocation(), Other.BoneTransform(OnBones.Value, Draws).GetLocation(), Along);
                    OnArm  = Names.Arm;
                }

                // Bot: Nearer limbs count for far more, and one just coming near for nothing, so the spot never jumps.
                const double Closeness  = (FadeDistance - Distance) / FMath::Max(Gap, 1.0);
                const double LimbWeight = Closeness * Closeness * Closeness;
                Weight += LimbWeight;
                WeightedSpot += LimbWeight * (OnMesh + (FfxPalm - On));
                WeightedShare += LimbWeight * (OnArm ? 1.0 - Draws.Of(*OnArm) * 0.5 : 1.0);
                if (OnArm) Arms.Of(*OnArm) += LimbWeight;
                if (Distance < Nearest)
                {
                    Nearest = Distance;
                    bNearest = true;
                }
            }
            if (!bNearest) return;
            NearestBody  = &Other;
            NearestDraws = Draws;
            NearestArms  = Arms;
        }

        // Bot: Whether the nearest body is a stand-in's mesh, rather than FFX's joints.
        bool IsOnStandIn() const { return NearestBody && NearestBody->Mesh; }
        double Share() const { return WeightedShare / Weight; }

        // Bot: As far off the bones as FFX's palm, backed out of the mesh's body the way the back of the hand faces.
        FVector Spot(const FFingertips& Fingertips) const
        {
            const FVector Carried = WeightedSpot / Weight;
            return IsOnStandIn() ? Carried + PalmBack * ClearanceAt(*NearestBody, NearestDraws, Carried, Fingertips, PalmBack) : Carried;
        }

        float Alpha() const
        {
            return float(FMath::SmoothStep(0.0, 1.0, (FadeDistance - Nearest) / FadeDistance));
        }
    };

    // Bot: Whether FFX puts a weapon in the actor's weapon hand that the hand holds, rather than wears.
    bool HoldsWeapon(const UFFXActor& Holder)
    {
        const FFFXPartyHold* Hold = FFXPartyHolds::Find(Holder.GetModelId());
        if (!Hold || Hold->Style == EFFXHoldStyle::Worn) return false;
        return Holder.GetHeldActors().ContainsByPredicate([](const UFFXActor* Held) { return Held->IsHeldAt(EFFXModelPoint::WeaponHand); });
    }

    // Bot: How much of the pose a mesh last showed is FFX's, from 0 to 1, rather than an animation a mod plays in its place.
    float FfxShareOf(const USkeletalMeshComponent& Mesh)
    {
        const UAnimInstance* Animation = Mesh.GetAnimInstance();
        return Animation ? 1.0f - Animation->GetCurveValue(FFFXAnimNode_Pose::ReplacedCurve) : 1.0f;
    }

    // Bot: With the fingers as shown and the hand turned to Rotation.
    FFingertips FingertipsOf(const USkeletalMeshComponent& Mesh, const FFXGripBones::FArm& Arm, const FVector& ShownPalm, const FQuat& Rotation)
    {
        const FQuat Turn = Rotation * Mesh.GetBoneTransform(Mesh.GetBoneIndex(Arm.Hand)).GetRotation().Inverse();
        FFingertips Fingertips;
        for (const FName& Name : Arm.Fingertips)
        {
            const int32 Bone = Mesh.GetBoneIndex(Name);
            if (Bone != INDEX_NONE) Fingertips.Add(Turn.RotateVector(Mesh.GetBoneTransform(Bone).GetLocation() - ShownPalm));
        }
        return Fingertips;
    }
}

const FFFXTouchTargets& FFFXHandsOnBodies::Update(const USkeletalMeshComponent& Mesh, const FFFXUntouchedArms& Untouched)
{
    FindTouches(Mesh, Untouched);
    return Targets;
}

void FFFXHandsOnBodies::FindTouches(const USkeletalMeshComponent& Mesh, const FFFXUntouchedArms& Untouched)
{
    Targets.Left.Alpha = Targets.Right.Alpha = 0.0f;

    const UWorld* World = Mesh.GetWorld();
    const UFFXActorSubsystem* Actors = World ? World->GetSubsystem<UFFXActorSubsystem>() : nullptr;
    const UFFXActor* FfxActor = Actors ? Actors->GetActorOf(Mesh.GetOwner()) : nullptr;
    if (!FfxActor || !World->GetSubsystem<UFFXPlayerSubsystem>()->IsHeldByScript()) return;

    UFFXActorPoses* Poses = World->GetSubsystem<UFFXActorPoses>();
    const USkeletalMesh* Asset = Mesh.GetSkeletalMeshAsset();
    if (!Poses || !Asset) return;

    FFFXActorClipPose Playing;
    if (!Poses->TryGetClipPose(*FfxActor, Playing)) return;

    // Bot: A mod's own animation places its hands itself.
    const float Strength = Playing.RoomMotionWeight * FfxShareOf(Mesh);
    if (Strength <= 0.0f || !MeasurePalms(*Asset)) return;

    FBodiesThisFrame& Frame = FBodiesThisFrame::Get(*Actors, *Poses);
    FBody* Self = Frame.GetBodies().FindByPredicate([FfxActor](const FBody& Body) { return Body.FfxActor == FfxActor; });
    if (!Self) return;

    FReach LeftReach{ FfxActor->GetSlot(), &FFXGripBones::OffArm() }, RightReach{ FfxActor->GetSlot(), &FFXGripBones::WeaponArm() };
    FHandTouches Hands{ GFrameCounter, { Untouched.Left }, { Untouched.Right } };
    const auto ShownPalm = [&Mesh](const FFXGripBones::FArm& Arm, const FFFXTouchTarget& Target)
    {
        return Mesh.GetBoneTransform(Mesh.GetBoneIndex(Arm.Hand)).TransformPosition(Target.PalmInHand);
    };
    const FVector LeftShown = ShownPalm(FFXGripBones::OffArm(), Targets.Left), RightShown = ShownPalm(FFXGripBones::WeaponArm(), Targets.Right);
    for (FBody& Other : Frame.GetBodies())
    {
        if (Other.FfxActor == FfxActor || !Frame.FindMiddle(Other)) continue;
        const bool bLeftNear = Other.IsNear(LeftShown), bRightNear = Other.IsNear(RightShown);
        if ((!bLeftNear && !bRightNear) || !Frame.Sample(*Self) || !Frame.Sample(Other)) continue;

        FPalm Palm;
        if (bLeftNear && Self->FindPalm(Self->Names->Left, false, Palm)) LeftReach.Add(Palm, Other);
        // Bot: A hand on a weapon stays on it.
        if (bRightNear && Self->FindPalm(Self->Names->Right, true, Palm) && !HoldsWeapon(*FfxActor)) RightReach.Add(Palm, Other);
    }

    const auto Aim = [&](const FReach& Reach, const FQuat& Facing, const FVector& Shown, FHandTouch& Touch, FFFXTouchTarget& Target)
    {
        if (Reach.Weight <= 0.0) return;
        Target.Alpha  = Reach.Alpha() * Strength;
        Target.Share  = float(Reach.Share());
        Touch.OnSlot  = Reach.NearestBody->FfxActor->GetSlot();
        Touch.DrawnBy = { Target.Alpha * Reach.NearestArms.Left / Reach.Weight, Target.Alpha * Reach.NearestArms.Right / Reach.Weight };

        const FQuat Rotation = Reach.PalmFacing * Facing.Inverse();
        Target.PalmSpot     = Mesh.GetComponentTransform().InverseTransformPosition(Reach.Spot(FingertipsOf(Mesh, *Reach.Arm, Shown, Rotation)));
        Target.HandRotation = Mesh.GetComponentTransform().InverseTransformRotation(Rotation);
    };
    Aim(LeftReach, LeftFacing, LeftShown, Hands.Left, Targets.Left);
    Aim(RightReach, RightFacing, RightShown, Hands.Right, Targets.Right);
    Frame.Keep(Mesh, Hands);
}

bool FFFXHandsOnBodies::MeasurePalms(const USkeletalMesh& Mesh)
{
    if (MeasuredMesh.Get() == &Mesh) return bHasPalms;
    MeasuredMesh = &Mesh;

    FString Error;
    const TOptional<FFFXPalm> Left  = FFFXPalm::OnMesh(Mesh, FFXGripBones::OffArm(), Error);
    const TOptional<FFFXPalm> Right = FFFXPalm::OnMesh(Mesh, FFXGripBones::WeaponArm(), Error);
    bHasPalms = Left.IsSet() && Right.IsSet();
    if (!bHasPalms)
    {
        UE_LOG(LogTemp, Error, TEXT("[touch] %s; its hands touch nothing"), *Error);
        return false;
    }
    LeftFacing  = Left->Facing();
    RightFacing = Right->Facing();
    Targets.Left.PalmInHand  = Left->Knuckles() * 0.5;
    Targets.Right.PalmInHand = Right->Knuckles() * 0.5;
    return true;
}
