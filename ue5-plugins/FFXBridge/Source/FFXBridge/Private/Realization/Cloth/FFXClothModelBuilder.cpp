#include "Realization/Cloth/FFXClothModelBuilder.h"

#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Realization/Cloth/FFXClothModel.h"
#include "glTFRuntimeParser.h"

namespace
{
    constexpr float WeldCentimetres = 0.01f;

    // Bot: Two neighbours this close to one line (the sine of their angle) give no turn around it.
    constexpr double LeastTurnSpread = 0.1;

    struct FWelded
    {
        TArray<int32> PointByVertex;
        TArray<int32> VertexByPoint;
        TArray<bool>  bFree;
    };

    FWelded Weld(const FFXBoundSegments::FSegment& Segment, const TArray<bool>& ClothFree)
    {
        FWelded Welded;
        TMap<FIntVector, int32> PointByCell;
        for (int32 Vertex = 0; Vertex < Segment.Positions.Num(); ++Vertex)
        {
            const FVector3f Cell = Segment.Positions[Vertex] / WeldCentimetres;
            const FIntVector Key(FMath::RoundToInt32(Cell.X), FMath::RoundToInt32(Cell.Y), FMath::RoundToInt32(Cell.Z));

            const int32* Known = PointByCell.Find(Key);
            int32 Point = Known ? *Known : INDEX_NONE;
            if (!Known)
            {
                Point = Welded.VertexByPoint.Add(Vertex);
                Welded.bFree.Add(true);
                PointByCell.Add(Key, Point);
            }

            Welded.PointByVertex.Add(Point);
            Welded.bFree[Point] &= ClothFree[Vertex];
        }
        return Welded;
    }

    // Bot: Builds one piece's links: triangle edges hold its size, and the far corners of two triangles sharing an edge
    // hold its shape.
    class FClothLinker
    {
    public:
        explicit FClothLinker(FFFXClothModel& InPiece) : Piece(InPiece) {}

        void AddTriangles(const TArray<uint32>& Indices, const TArray<int32>& PointByVertex)
        {
            TMap<FIntPoint, TArray<int32>> CornersByEdge;
            for (int32 First = 0; First + 2 < Indices.Num(); First += 3)
            {
                const int32 Corners[3] = { PointByVertex[Indices[First]], PointByVertex[Indices[First + 1]], PointByVertex[Indices[First + 2]] };
                if (Corners[0] == Corners[1] || Corners[1] == Corners[2] || Corners[2] == Corners[0]) continue;

                Piece.Triangles.Emplace(Corners[0], Corners[1], Corners[2]);

                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    CornersByEdge.FindOrAdd(EdgeKey(Corners[(Corner + 1) % 3], Corners[(Corner + 2) % 3])).AddUnique(Corners[Corner]);
                }
            }

            for (const TPair<FIntPoint, TArray<int32>>& Edge : CornersByEdge) Add(Edge.Key.X, Edge.Key.Y, false);
            for (const TPair<FIntPoint, TArray<int32>>& Edge : CornersByEdge)
            {
                for (int32 One = 0; One < Edge.Value.Num(); ++One)
                {
                    for (int32 Other = One + 1; Other < Edge.Value.Num(); ++Other) Add(Edge.Value[One], Edge.Value[Other], true);
                }
            }
        }

        // Bot: FFX meshes some tassels in pieces, not all touching a pin; each hangs from the nearest point that does.
        void HangLoosePieces()
        {
            TArray<bool> bHung;
            bHung.Init(false, Piece.Points.Num());
            for (int32 Point = 0; Point < Piece.Points.Num(); ++Point)
            {
                if (Piece.Points[Point].IsPinned()) MarkPiece(Point, bHung);
            }
            if (!bHung.Contains(true)) return;

            while (bHung.Contains(false))
            {
                int32 Loose = INDEX_NONE, Hook = INDEX_NONE;
                double Nearest = TNumericLimits<double>::Max();
                for (int32 A = 0; A < bHung.Num(); ++A)
                {
                    for (int32 B = 0; B < bHung.Num(); ++B)
                    {
                        if (bHung[A] || !bHung[B]) continue;

                        const double Distance = FVector::DistSquared(Piece.Points[A].Rest, Piece.Points[B].Rest);
                        if (Distance >= Nearest) continue;

                        Nearest = Distance;
                        Loose = A;
                        Hook = B;
                    }
                }
                Add(Loose, Hook, false);
                MarkPiece(Loose, bHung);
            }
        }

        void AddTethers()
        {
            TArray<double> Reach;
            TArray<int32>  Pin;
            Reach.Init(TNumericLimits<double>::Max(), Piece.Points.Num());
            Pin.Init(INDEX_NONE, Piece.Points.Num());
            for (int32 Point = 0; Point < Piece.Points.Num(); ++Point)
            {
                if (!Piece.Points[Point].IsPinned()) continue;
                Reach[Point] = 0.0;
                Pin[Point]   = Point;
            }

            bool bShortened = true;
            while (bShortened)
            {
                bShortened = false;
                for (const FFFXClothLink& Link : Piece.Links)
                {
                    if (Link.bBend) continue;
                    bShortened |= Shorten(Link.A, Link.B, Link.Length, Reach, Pin);
                    bShortened |= Shorten(Link.B, Link.A, Link.Length, Reach, Pin);
                }
            }

            for (int32 Point = 0; Point < Piece.Points.Num(); ++Point)
            {
                if (!Piece.Points[Point].IsPinned() && Pin[Point] != INDEX_NONE) Piece.Tethers.Add({ Pin[Point], Point, Reach[Point] });
            }
        }

        void PickTurnNeighbours()
        {
            for (int32 Point = 0; Point < Piece.Points.Num(); ++Point)
            {
                FFFXClothPoint& Turned = Piece.Points[Point];
                TArray<int32> Neighbours;
                ForEachNeighbour(Point, [&Neighbours](int32 To) { Neighbours.AddUnique(To); });
                if (Neighbours.IsEmpty()) continue;

                Turned.TurnNeighbours[0] = Neighbours[0];
                double Widest = LeastTurnSpread;
                for (int32 One = 0; One < Neighbours.Num(); ++One)
                {
                    for (int32 Other = One + 1; Other < Neighbours.Num(); ++Other)
                    {
                        const double Spread = FVector::CrossProduct(DirectionFrom(Turned, Neighbours[One]), DirectionFrom(Turned, Neighbours[Other])).Size();
                        if (Spread <= Widest) continue;

                        Widest = Spread;
                        Turned.TurnNeighbours[0] = Neighbours[One];
                        Turned.TurnNeighbours[1] = Neighbours[Other];
                    }
                }
            }
        }

        void ShareArea()
        {
            double Area = 0.0;
            for (const FIntVector& Triangle : Piece.Triangles)
            {
                const FVector& A = Piece.Points[Triangle.X].Rest;
                Area += 0.5 * FVector::CrossProduct(Piece.Points[Triangle.Y].Rest - A, Piece.Points[Triangle.Z].Rest - A).Size();
            }
            for (FFFXClothPoint& Point : Piece.Points) Point.Area = Area / Piece.Points.Num();
        }

    private:
        static FIntPoint EdgeKey(int32 A, int32 B) { return FIntPoint(FMath::Min(A, B), FMath::Max(A, B)); }

        static bool Shorten(int32 From, int32 To, double Length, TArray<double>& Reach, TArray<int32>& Pin)
        {
            if (Pin[From] == INDEX_NONE || Reach[From] + Length >= Reach[To]) return false;
            Reach[To] = Reach[From] + Length;
            Pin[To]   = Pin[From];
            return true;
        }

        FVector DirectionFrom(const FFFXClothPoint& From, int32 To) const { return (Piece.Points[To].Rest - From.Rest).GetSafeNormal(); }

        void Add(int32 A, int32 B, bool bBend)
        {
            const FIntPoint Key = EdgeKey(A, B);
            if (A == B || Linked.Contains(Key) || (Piece.Points[A].IsPinned() && Piece.Points[B].IsPinned())) return;

            Linked.Add(Key);
            Piece.Links.Add({ A, B, FVector::Dist(Piece.Points[A].Rest, Piece.Points[B].Rest), bBend });
        }

        void ForEachNeighbour(int32 Point, TFunctionRef<void(int32)> Visit) const
        {
            for (const FFFXClothLink& Link : Piece.Links)
            {
                if (Link.bBend) continue;
                if (Link.A == Point) Visit(Link.B);
                else if (Link.B == Point) Visit(Link.A);
            }
        }

        void MarkPiece(int32 Start, TArray<bool>& bMarked) const
        {
            if (bMarked[Start]) return;

            bMarked[Start] = true;
            TArray<int32> Queue = { Start };
            for (int32 Next = 0; Next < Queue.Num(); ++Next)
            {
                const int32 From = Queue[Next];
                ForEachNeighbour(From, [&](int32 To)
                {
                    if (bMarked[To]) return;
                    bMarked[To] = true;
                    Queue.Add(To);
                });
            }
        }

        FFFXClothModel& Piece;
        TSet<FIntPoint> Linked;
    };

    TArray<FTransform> RestPose(const TArray<FglTFRuntimeBone>& Bones)
    {
        TArray<FTransform> Rest;
        for (const FglTFRuntimeBone& Bone : Bones)
        {
            const FTransform World = Bone.ParentIndex != INDEX_NONE ? Bone.Transform * Rest[Bone.ParentIndex] : Bone.Transform;
            Rest.Add(World);
        }
        return Rest;
    }

    FFFXClothPoint AnchoredPoint(const FVector& Rest, TConstArrayView<FFXBoundSegments::FInfluence> Influences, const TArray<FTransform>& RestPose)
    {
        FFFXClothPoint Point;
        Point.Rest = Rest;
        float Heaviest = 0.0f;
        for (const FFXBoundSegments::FInfluence& Influence : Influences)
        {
            Point.Anchors.Add({ Influence.Bone, RestPose[Influence.Bone].InverseTransformPosition(Rest), Influence.Weight });
            if (Influence.Weight <= Heaviest) continue;

            Heaviest = Influence.Weight;
            Point.ParentBone = Influence.Bone;
        }
        return Point;
    }
}

FFFXClothModel FFXClothModelBuilder::Build(const TArray<FFFXMeshSegment>& Segments, TArray<FFXBoundSegments::FSegment>& Bound, TArray<FglTFRuntimeBone>& Bones)
{
    FFFXClothModel Model;
    const TArray<FTransform> Rest = RestPose(Bones);

    for (int32 Index = 0; Index < Segments.Num(); ++Index)
    {
        if (Segments[Index].ClothFree.IsEmpty()) continue;

        FFXBoundSegments::FSegment& Segment = Bound[Index];
        const FWelded Welded = Weld(Segment, Segments[Index].ClothFree);
        if (!Welded.bFree.Contains(false))
        {
            UE_LOG(LogTemp, Warning, TEXT("[realized] segment %d is cloth with nothing pinned, so it stays rigid"), Index);
            continue;
        }
        if (!Welded.bFree.Contains(true)) continue;

        FFFXClothModel Piece;

        for (int32 PointIndex = 0; PointIndex < Welded.VertexByPoint.Num(); ++PointIndex)
        {
            const int32 Vertex = Welded.VertexByPoint[PointIndex];
            FFFXClothPoint& Point = Piece.Points.Add_GetRef(AnchoredPoint(FVector(Segment.Positions[Vertex]), Segment.Influences[Vertex], Rest));
            if (!Welded.bFree[PointIndex]) continue;

            FglTFRuntimeBone& Bone = Bones.AddDefaulted_GetRef();
            Bone.BoneName    = FString::Printf(TEXT("Cloth_%d_%d"), Index, PointIndex);
            Bone.ParentIndex = Point.ParentBone;
            Bone.Transform   = FTransform(Point.Rest).GetRelativeTransform(Rest[Point.ParentBone]);
            Point.Bone = Bones.Num() - 1;
        }

        for (int32 Vertex = 0; Vertex < Welded.PointByVertex.Num(); ++Vertex)
        {
            const FFFXClothPoint& Point = Piece.Points[Welded.PointByVertex[Vertex]];
            if (Point.IsPinned()) continue;

            Segment.Influences[Vertex].Reset();
            Segment.Influences[Vertex].Add({ Point.Bone, 1.0f });
        }

        Link(Piece, Segment.Indices, Welded.PointByVertex);
        Model.Append(Piece);
    }
    return Model;
}

void FFXClothModelBuilder::Link(FFFXClothModel& Piece, const TArray<uint32>& Indices, const TArray<int32>& PointByVertex)
{
    FClothLinker Linker(Piece);
    Linker.AddTriangles(Indices, PointByVertex);
    Linker.HangLoosePieces();
    Linker.AddTethers();
    Linker.PickTurnNeighbours();
    Linker.ShareArea();
}
