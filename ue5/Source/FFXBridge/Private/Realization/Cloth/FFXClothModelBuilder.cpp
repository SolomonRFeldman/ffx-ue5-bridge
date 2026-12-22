#include "Realization/Cloth/FFXClothModelBuilder.h"

#include "CharacterAnimation/Skeleton/FFXClothData.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "glTFRuntimeParser.h"

namespace
{
    constexpr double PsUnitsPerModelUnit = 1000.0;

    constexpr double FfxSolvesPerSecond = 30.0;
    constexpr double WorldGravity       = 980.0;

    constexpr double LeastBindWeight = 1.0e-4;

    double ToCentimetres(double PsUnits) { return PsUnits / PsUnitsPerModelUnit * FFXModelBasis::UnitsToCentimetres; }

    FFFXClothLink ToLink(const FFFXClothData::FLink& Ffx, int32 A, int32 B)
    {
        using ERule = FFFXClothLink::ERule;
        const ERule Rule = Ffx.Type <= 2 ? ERule::AtMost : Ffx.Type <= 4 ? ERule::AtLeast : ERule::Exactly;
        return { A, B, ToCentimetres(Ffx.Length), Rule, Ffx.Type % 2 != 0 };
    }

    TArray<FTransform> RestPose(const TArray<FglTFRuntimeBone>& Bones)
    {
        TArray<FTransform> Rest;
        for (const FglTFRuntimeBone& Bone : Bones) Rest.Add(Bone.ParentIndex != INDEX_NONE ? Bone.Transform * Rest[Bone.ParentIndex] : Bone.Transform);
        return Rest;
    }

    // Bot: The weights of A, B and C that give the triangle's point nearest P (Ericson, Real-Time Collision Detection 5.1.5).
    FVector NearestOnTriangle(const FVector& P, const FVector& A, const FVector& B, const FVector& C)
    {
        const FVector AB = B - A, AC = C - A, AP = P - A;
        const double D1 = AB | AP, D2 = AC | AP;
        if (D1 <= 0.0 && D2 <= 0.0) return FVector(1.0, 0.0, 0.0);

        const FVector BP = P - B;
        const double D3 = AB | BP, D4 = AC | BP;
        if (D3 >= 0.0 && D4 <= D3) return FVector(0.0, 1.0, 0.0);

        const double VC = D1 * D4 - D3 * D2;
        if (VC <= 0.0 && D1 >= 0.0 && D3 <= 0.0)
        {
            const double V = D1 / (D1 - D3);
            return FVector(1.0 - V, V, 0.0);
        }

        const FVector CP = P - C;
        const double D5 = AB | CP, D6 = AC | CP;
        if (D6 >= 0.0 && D5 <= D6) return FVector(0.0, 0.0, 1.0);

        const double VB = D5 * D2 - D1 * D6;
        if (VB <= 0.0 && D2 >= 0.0 && D6 <= 0.0)
        {
            const double W = D2 / (D2 - D6);
            return FVector(1.0 - W, 0.0, W);
        }

        const double VA = D3 * D6 - D5 * D4;
        if (VA <= 0.0 && D4 - D3 >= 0.0 && D5 - D6 >= 0.0)
        {
            const double W = (D4 - D3) / ((D4 - D3) + (D5 - D6));
            return FVector(0.0, 1.0 - W, W);
        }

        const double Denominator = 1.0 / (VA + VB + VC);
        const double V = VB * Denominator, W = VC * Denominator;
        return FVector(1.0 - V - W, V, W);
    }

    // Bot: Turns FFX's patches into the model, one group each, in FFX's order.
    class FClothAssembly
    {
    public:
        FClothAssembly(const FFFXClothData& InFfx, const TArray<FFFXSkeletonJoint>& FfxJoints, const TArray<FFFXMeshSegment>& InSegments,
                       const FFXBoundSegments::FCarrier& InCarrier, TArray<FFXBoundSegments::FSegment>& InBound, TArray<FglTFRuntimeBone>& InBones)
            : Ffx(InFfx), Segments(InSegments), Carrier(InCarrier), Bound(InBound), Bones(InBones)
            , BindWorld(FFFXSkeletonFile::BindWorldPoses(FfxJoints)), Rest(RestPose(InBones))
        {
        }

        bool Assemble(FString& Error)
        {
            Model.TrailVertical   = Ffx.TrailVertical;
            Model.TrailHorizontal = Ffx.TrailHorizontal;
            Model.TrailLimit      = Ffx.TrailLimit;
            for (int32 Patch = 0; Patch < Ffx.Patches.Num(); ++Patch)
            {
                if (!AddPatch(Patch, Error)) return false;
            }
            return AddColliders(Error) && BindVertices(Error);
        }

        FFFXClothModel Model;

    private:
        bool IsBone(int32 FfxBone) const { return BindWorld.IsValidIndex(FfxBone); }

        FVector ToModel(int32 FfxBone, const FVector3f& PsPosition) const
        {
            return BindWorld[FfxBone].TransformPosition(FVector(PsPosition) / PsUnitsPerModelUnit);
        }

        FFFXClothPoint AnchoredPoint(const FVector& Position, TConstArrayView<FFXBoundSegments::FInfluence> Influences) const
        {
            FFFXClothPoint Point;
            Point.Rest = Position;
            float Heaviest = 0.0f;
            for (const FFXBoundSegments::FInfluence& Influence : Influences)
            {
                Point.Anchors.Add({ Influence.Bone, Rest[Influence.Bone].InverseTransformPosition(Position), Influence.Weight });
                if (Influence.Weight <= Heaviest) continue;

                Heaviest = Influence.Weight;
                Point.ParentBone = Influence.Bone;
                Point.ParentRest = Rest[Influence.Bone].GetRotation();
            }
            return Point;
        }

        bool AddSkin(int32 PatchIndex, const TArray<FFFXClothData::FInfluence>& Skin, TArray<FFXBoundSegments::FInfluence>& Out, FString& Error) const
        {
            float Total = 0.0f;
            for (const FFFXClothData::FInfluence& Influence : Skin)
            {
                if (!IsBone(Influence.Bone))
                {
                    Error = FString::Printf(TEXT("patch %d is skinned to bone %d of %d"), PatchIndex, Influence.Bone, BindWorld.Num());
                    return false;
                }
                Out.Add({ Carrier.BoneOf(Influence.Bone), Influence.Weight });
                Total += Influence.Weight;
            }
            for (FFXBoundSegments::FInfluence& Influence : Out) Influence.Weight /= Total;
            return true;
        }

        bool AddPatch(int32 PatchIndex, FString& Error)
        {
            const FFFXClothData::FPatch& Patch = Ffx.Patches[PatchIndex];
            if (!IsBone(Patch.Bone))
            {
                Error = FString::Printf(TEXT("patch %d is on bone %d of %d"), PatchIndex, Patch.Bone, BindWorld.Num());
                return false;
            }

            FFFXClothGroup& Group = Model.Groups.AddDefaulted_GetRef();
            Group.First        = Model.Points.Num();
            Group.GravityScale = FFXClothModelBuilder::GravityScale(Patch.Gravity);
            Group.Retention    = FMath::Clamp(double(Patch.Retention), 0.0, 1.0);
            Group.ColliderScale = Patch.ColliderScale;

            // Bot: FFX simulates a patch in its part bone's frame, its pins copied each frame from the part's vertices, which
            // it has just posed by their skin, or left riding the part bone.
            const FFXBoundSegments::FInfluence OnPartBone[] = { { Carrier.BoneOf(Patch.Bone), 1.0f } };
            Group.Frame = OnPartBone[0].Bone;
            for (int32 Particle = 0; Particle < Patch.Particles.Num(); ++Particle)
            {
                const FVector ModelPosition = ToModel(Patch.Bone, Patch.Particles[Particle]);
                TArray<FFXBoundSegments::FInfluence> OnSkin;
                if (!AddSkin(PatchIndex, Patch.Skin[Particle], OnSkin, Error)) return false;

                const TConstArrayView<FFXBoundSegments::FInfluence> On = OnSkin.IsEmpty() ? MakeArrayView(OnPartBone) : MakeArrayView(OnSkin);
                FFFXClothPoint& Point = Model.Points.Add_GetRef(AnchoredPoint(Carrier.Carry(ModelPosition, On), On));
                Point.bPinned  = Particle < Patch.Pinned;
                Point.bSkinned = !OnSkin.IsEmpty();
                Point.bSkipsColliders = Particle >= Patch.Particles.Num() - Patch.Tail;
                ParticleModelPositions.Add(ModelPosition);

                FglTFRuntimeBone& Bone = Bones.AddDefaulted_GetRef();
                Bone.BoneName    = FString::Printf(TEXT("Cloth_%d_%d"), PatchIndex, Particle);
                Bone.ParentIndex = Point.ParentBone;
                Bone.Transform   = FTransform(Point.Rest).GetRelativeTransform(Rest[Point.ParentBone]);
                Point.Bone = Bones.Num() - 1;
            }

            for (const FFFXClothData::FBonePoint& BonePoint : Patch.BonePoints)
            {
                if (!IsBone(BonePoint.Bone))
                {
                    Error = FString::Printf(TEXT("patch %d has a point on bone %d of %d"), PatchIndex, BonePoint.Bone, BindWorld.Num());
                    return false;
                }

                const FFXBoundSegments::FInfluence OnBone[] = { { Carrier.BoneOf(BonePoint.Bone), 1.0f } };
                FFFXClothPoint& Point = Model.Points.Add_GetRef(AnchoredPoint(Carrier.Carry(ToModel(BonePoint.Bone, BonePoint.Offset), OnBone), OnBone));
                Point.bPinned = true;
                ParticleModelPositions.Add(FVector::ZeroVector);
            }

            Group.Count = Model.Points.Num() - Group.First;
            for (const FFFXClothData::FLink& Link : Patch.Links)
            {
                if (Link.A >= Group.Count || Link.B >= Group.Count)
                {
                    Error = FString::Printf(TEXT("patch %d links %d to %d of its %d points"), PatchIndex, Link.A, Link.B, Group.Count);
                    return false;
                }
                Model.Links.Add(ToLink(Link, Group.First + Link.A, Group.First + Link.B));
            }

            for (const FIntVector& Triangle : Patch.Triangles)
            {
                if (Triangle.GetMax() >= Patch.Particles.Num())
                {
                    Error = FString::Printf(TEXT("patch %d has a triangle past its %d particles"), PatchIndex, Patch.Particles.Num());
                    return false;
                }
                Group.Triangles.Add(Triangle + FIntVector(Group.First));
            }

            for (const int32 Collider : Patch.Colliders)
            {
                if (!Ffx.Colliders.IsValidIndex(Collider))
                {
                    Error = FString::Printf(TEXT("patch %d names collider %d of %d"), PatchIndex, Collider, Ffx.Colliders.Num());
                    return false;
                }
                Group.Colliders.Add(Collider);
            }
            return true;
        }

        bool AddColliders(FString& Error)
        {
            for (int32 Index = 0; Index < Ffx.Colliders.Num(); ++Index)
            {
                const FFFXClothData::FCollider& Source = Ffx.Colliders[Index];
                if (!IsBone(Source.Bone))
                {
                    Error = FString::Printf(TEXT("collider %d is on bone %d of %d"), Index, Source.Bone, BindWorld.Num());
                    return false;
                }

                const FFXBoundSegments::FInfluence OnBone[] = { { Carrier.BoneOf(Source.Bone), 1.0f } };
                const FVector Centre = Carrier.Carry(ToModel(Source.Bone, Source.Centre), OnBone);
                const FVector Axis   = Carrier.CarryDirection(BindWorld[Source.Bone].TransformVector(FVector(Source.Axis)), OnBone);

                FFFXClothCollider& Collider = Model.Colliders.AddDefaulted_GetRef();
                Collider.Bone   = OnBone[0].Bone;
                Collider.Local  = FTransform(FQuat::FindBetweenNormals(FVector::ZAxisVector, Axis), Centre).GetRelativeTransform(Rest[Collider.Bone]);
                Collider.Radius = ToCentimetres(Source.Radius);

                switch (Source.Shape)
                {
                case FFFXClothData::EShape::Sphere:
                    Collider.Shape = FFFXClothCollider::EShape::Sphere;
                    break;
                case FFFXClothData::EShape::Plane:
                    Collider.Shape = FFFXClothCollider::EShape::Plane;
                    break;
                case FFFXClothData::EShape::Ellipsoid:
                    Collider.Shape      = FFFXClothCollider::EShape::Ellipsoid;
                    Collider.HalfLength = Collider.Radius / Source.AxisFactor;
                    break;
                default:
                    Error = FString::Printf(TEXT("collider %d has shape %d, which FFX doesn't solve"), Index, int32(Source.Shape));
                    return false;
                }
            }
            return true;
        }

        // Bot: Each painted vertex follows the nearest point of the triangle FFX tied it to.
        // The mesh's influences change only once every vertex has its triangle.
        bool BindVertices(FString& Error)
        {
            struct FBinding
            {
                int32 Segment = INDEX_NONE;
                int32 Vertex = INDEX_NONE;
                FIntVector Corners;
                FVector Weights;
            };
            TArray<FBinding> Bindings;

            for (const FFFXClothData::FSegment& Clothed : Ffx.Segments)
            {
                const FFFXSegmentId Id = { uint16(Clothed.Mesh), uint16(Clothed.Segment) };
                const int32 SegmentIndex = Segments.IndexOfByPredicate([&Id](const FFFXMeshSegment& Segment) { return Segment.Id == Id; });
                if (SegmentIndex == INDEX_NONE || !Model.Groups.IsValidIndex(Clothed.Patch))
                {
                    Error = FString::Printf(TEXT("mesh %d segment %d, on patch %d of %d, isn't the mesh's"), Clothed.Mesh, Clothed.Segment, Clothed.Patch, Model.Groups.Num());
                    return false;
                }

                const FFFXMeshSegment& Segment = Segments[SegmentIndex];
                const TArray<FIntVector>& Triangles = Model.Groups[Clothed.Patch].Triangles;
                if (Clothed.Triangles.Num() != Segment.Positions.Num())
                {
                    Error = FString::Printf(TEXT("segment %d has %d vertices, %d of them tied"), SegmentIndex, Segment.Positions.Num(), Clothed.Triangles.Num());
                    return false;
                }

                for (int32 Vertex = 0; Vertex < Clothed.Triangles.Num(); ++Vertex)
                {
                    const uint16 Triangle = Clothed.Triangles[Vertex];
                    if (Triangle == FFFXClothData::FSegment::NoTriangle) continue;

                    if (!Triangles.IsValidIndex(Triangle))
                    {
                        Error = FString::Printf(TEXT("segment %d's vertex %d is on triangle %d of %d"), SegmentIndex, Vertex, Triangle, Triangles.Num());
                        return false;
                    }

                    const FIntVector& Corners = Triangles[Triangle];
                    Bindings.Add({ SegmentIndex, Vertex, Corners,
                                   NearestOnTriangle(FVector(Segment.Positions[Vertex]), ParticleModelPositions[Corners.X], ParticleModelPositions[Corners.Y], ParticleModelPositions[Corners.Z]) });
                }
            }

            for (const FBinding& Binding : Bindings)
            {
                TArray<FFXBoundSegments::FInfluence, TInlineAllocator<4>>& Influences = Bound[Binding.Segment].Influences[Binding.Vertex];
                Influences.Reset();
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    if (Binding.Weights[Corner] >= LeastBindWeight) Influences.Add({ Model.Points[Binding.Corners[Corner]].Bone, float(Binding.Weights[Corner]) });
                }
            }
            return true;
        }

        const FFFXClothData& Ffx;
        const TArray<FFFXMeshSegment>& Segments;
        const FFXBoundSegments::FCarrier& Carrier;
        TArray<FFXBoundSegments::FSegment>& Bound;
        TArray<FglTFRuntimeBone>& Bones;
        const TArray<FMatrix> BindWorld;
        const TArray<FTransform> Rest;

        // Bot: Per point, where FFX's model space has it; bone points, which no triangle names, are left at zero.
        TArray<FVector> ParticleModelPositions;
    };

    void GatherNeighbours(FFFXClothModel& Model)
    {
        for (const FFFXClothGroup& Group : Model.Groups)
        {
            for (const FIntVector& Triangle : Group.Triangles)
            {
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    TArray<int32>& Neighbours = Model.Points[Triangle[Corner]].Neighbours;
                    Neighbours.AddUnique(Triangle[(Corner + 1) % 3]);
                    Neighbours.AddUnique(Triangle[(Corner + 2) % 3]);
                }
            }
        }
    }

    void ShareArea(FFFXClothModel& Model)
    {
        for (const FFFXClothGroup& Group : Model.Groups)
        {
            double Area = 0.0;
            for (const FIntVector& Triangle : Group.Triangles)
            {
                const FVector& A = Model.Points[Triangle.X].Rest;
                Area += 0.5 * FVector::CrossProduct(Model.Points[Triangle.Y].Rest - A, Model.Points[Triangle.Z].Rest - A).Size();
            }
            for (int32 Point = Group.First; Point < Group.First + Group.Count; ++Point) Model.Points[Point].Area = Area / Group.Count;
        }
    }
}

FFFXClothModel FFXClothModelBuilder::Build(const FFFXClothData& Ffx, const TArray<FFFXSkeletonJoint>& FfxJoints, const TArray<FFFXMeshSegment>& Segments,
                                           const FFXBoundSegments::FCarrier& Carrier, TArray<FFXBoundSegments::FSegment>& Bound, TArray<FglTFRuntimeBone>& Bones)
{
    if (Ffx.IsEmpty()) return FFFXClothModel();

    const int32 UnclothedBones = Bones.Num();

    FClothAssembly Assembly(Ffx, FfxJoints, Segments, Carrier, Bound, Bones);
    FString Error;
    if (!Assembly.Assemble(Error))
    {
        UE_LOG(LogTemp, Error, TEXT("[realized] FFX's cloth doesn't fit the mesh (%s); it stays rigid"), *Error);
        Bones.SetNum(UnclothedBones);
        return FFFXClothModel();
    }

    Finish(Assembly.Model);
    return MoveTemp(Assembly.Model);
}

// Bot: FFX moves a free particle by twice its patch's gravity every frame.
double FFXClothModelBuilder::GravityScale(double FfxGravity)
{
    return 2.0 * ToCentimetres(FfxGravity) * FMath::Square(FfxSolvesPerSecond) / WorldGravity;
}

void FFXClothModelBuilder::Finish(FFFXClothModel& Model)
{
    GatherNeighbours(Model);
    ShareArea(Model);
}
