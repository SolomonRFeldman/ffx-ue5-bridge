#include "Algo/Reverse.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/Cloth/FFXClothModelBuilder.h"
#include "Realization/Cloth/FFXClothSolver.h"
#include "Realization/FFXClothSettings.h"

// Bot: Realized cloth moves as FFX's own solver moves it, and narrow ribbons fly as FFX's weapon cloth does in the intro's wind.
namespace FFXClothNaturalness
{
    constexpr double FrameSeconds      = 1.0 / 30.0;
    constexpr double Gravity           = 980.0;
    constexpr double SettleSeconds     = 8.0;
    constexpr double AverageSeconds    = 4.0;

    // Bot: The gravity most of FFX's patches carry, which the solver's air is set against.
    constexpr double UsualFfxGravity   = 200.0;

    // Bot: The gusts of the room's wind, an FFX Wind Source at its defaults.
    constexpr double GustShare         = 0.2;
    constexpr double GustsPerSecond    = 0.5;

    // Bot: In the intro FFX's wind is 0.4, which the room's wind makes 5.6 m/s; there FFX's Brotherhood's flag
    // flies 29 degrees out, its streamer 32, and they stray about 6.
    constexpr double CalmMetresPerSecond       = 1.0;
    constexpr double CalmMostDegrees           = 10.0;
    constexpr double IntroMetresPerSecond      = 5.6;
    constexpr double IntroFfxFlagDegrees       = 29.0;
    constexpr double IntroFfxStreamerDegrees   = 32.0;
    constexpr double IntroToleranceDegrees     = 8.0;
    constexpr double IntroLeastFlutterDegrees  = 2.0;

    // Bot: Cloth hung from its pins, with the points whose middles give its top and its tip.
    struct FHangingCloth
    {
        FString Name;
        FFFXClothModel Model;
        TArray<int32> Top;
        TArray<int32> Bottom;
    };

    constexpr double RibbonRetention = 0.98;

    // Bot: One group, its triangles' edges pull-only links at their rest lengths.
    FHangingCloth Link(FString Name, TArray<FFFXClothPoint> Points, const TArray<uint32>& Indices, TArray<int32> Top, TArray<int32> Bottom, double FfxGravity = UsualFfxGravity)
    {
        FHangingCloth Cloth{ MoveTemp(Name), {}, MoveTemp(Top), MoveTemp(Bottom) };
        FFFXClothModel& Model = Cloth.Model;
        Model.Points = MoveTemp(Points);

        FFFXClothGroup& Group = Model.Groups.AddDefaulted_GetRef();
        Group.Count   = Model.Points.Num();
        Group.Retention = RibbonRetention;
        Group.GravityScale = FFXClothModelBuilder::GravityScale(FfxGravity);

        TSet<TPair<int32, int32>> Edges;
        for (int32 Corner = 0; Corner + 2 < Indices.Num(); Corner += 3)
        {
            const FIntVector Triangle(Indices[Corner], Indices[Corner + 1], Indices[Corner + 2]);
            Group.Triangles.Add(Triangle);
            for (int32 Side = 0; Side < 3; ++Side)
            {
                const int32 A = Triangle[Side], B = Triangle[(Side + 1) % 3];
                if (Edges.Contains({ FMath::Min(A, B), FMath::Max(A, B) })) continue;

                Edges.Add({ FMath::Min(A, B), FMath::Max(A, B) });
                Model.Links.Add({ A, B, FVector::Dist(Model.Points[A].Rest, Model.Points[B].Rest) });
            }
        }

        FFXClothModelBuilder::Finish(Model);
        return Cloth;
    }

    FFFXClothPoint MakePoint(const FVector& Rest, bool bPinned, int32 Index)
    {
        FFFXClothPoint Point;
        Point.Rest    = Rest;
        Point.Bone    = Index;
        Point.bPinned = bPinned;
        return Point;
    }

    // Bot: Pinned along its top edge, hanging straight down, its face toward X.
    FHangingCloth MakeRibbon(double Length, double Width, int32 Rows)
    {
        TArray<FFFXClothPoint> Points;
        for (int32 Row = 0; Row <= Rows; ++Row)
        {
            for (int32 Side = 0; Side < 2; ++Side) Points.Add(MakePoint(FVector(0.0, Width * Side, -Length * Row / Rows), Row == 0, Points.Num()));
        }

        TArray<uint32> Indices;
        for (int32 Row = 0; Row < Rows; ++Row)
        {
            const uint32 TopLeft = Row * 2, TopRight = TopLeft + 1, BottomLeft = TopLeft + 2, BottomRight = TopLeft + 3;
            Indices.Append({ TopLeft, BottomLeft, TopRight, TopRight, BottomLeft, BottomRight });
        }
        return Link(FString::Printf(TEXT("%3.0fx%2.0f cm, %2d rows"), Length, Width, Rows), MoveTemp(Points), Indices, { 0, 1 }, { Rows * 2, Rows * 2 + 1 });
    }

    // Bot: A made-up ribbon with the kinds of link FFX's weapon cloth has, each moving only the point it names second: sides
    // and rungs that hold their length and diagonals that only pull.
    FHangingCloth MakeWeaponRibbon(double Length, double Width, int32 Rows, double FfxGravity, double Retention)
    {
        FHangingCloth Cloth{ FString::Printf(TEXT("%.0fx%.0f cm weapon ribbon"), Length, Width), {}, { 0, 1 }, { Rows * 2, Rows * 2 + 1 } };
        FFFXClothModel& Model = Cloth.Model;
        for (int32 Row = 0; Row <= Rows; ++Row)
        {
            for (int32 Side = 0; Side < 2; ++Side) Model.Points.Add(MakePoint(FVector(0.0, Width * Side, -Length * Row / Rows), Row == 0, Model.Points.Num()));
        }

        FFFXClothGroup& Group = Model.Groups.AddDefaulted_GetRef();
        Group.Count        = Model.Points.Num();
        Group.Retention    = Retention;
        Group.GravityScale = FFXClothModelBuilder::GravityScale(FfxGravity);

        using ERule = FFFXClothLink::ERule;
        const auto Join = [&Model](int32 A, int32 B, ERule Rule) { Model.Links.Add({ A, B, FVector::Dist(Model.Points[A].Rest, Model.Points[B].Rest), Rule, true }); };
        for (int32 Row = 0; Row < Rows; ++Row)
        {
            const int32 TopLeft = Row * 2, TopRight = TopLeft + 1, BottomLeft = TopLeft + 2, BottomRight = TopLeft + 3;
            Group.Triangles.Append({ FIntVector(TopLeft, BottomLeft, TopRight), FIntVector(TopRight, BottomLeft, BottomRight) });
            Join(TopLeft, BottomLeft, ERule::Exactly);
            Join(TopRight, BottomRight, ERule::Exactly);
            Join(TopRight, BottomLeft, ERule::AtMost);
            Join(BottomLeft, BottomRight, ERule::Exactly);
        }
        FFXClothModelBuilder::Finish(Model);
        return Cloth;
    }

    struct FHanging
    {
        const FHangingCloth& Cloth;
        FFFXClothSettings Settings;
        FFFXClothSolver Solver;
        TArray<FVector> Targets;
        TArray<FTransform> Colliders;
        TArray<FTransform> Frames = { FTransform::Identity };
        FVector ActorLocation = FVector::ZeroVector;
        bool bInBattle = false;
        TOptional<double> FloorHeight;
        FVector Down = -FVector::ZAxisVector;
        double Clock = 0.0;

        FHanging(const FHangingCloth& InCloth, const FFFXClothSettings& InSettings)
            : Cloth(InCloth)
            , Settings(InSettings)
            , Solver(Cloth.Model, Settings)
        {
            for (const FFFXClothPoint& Point : Cloth.Model.Points) Targets.Add(Point.Rest);
            for (const FFFXClothCollider& Collider : Cloth.Model.Colliders) Colliders.Add(Collider.Local);
            Solver.Advance(Pose(), 1, {});
        }

        FFFXClothPose Pose() const { return { Targets, Colliders, Frames, 1.0, ActorLocation, bInBattle, FloorHeight }; }

        void Run(double Seconds, const FVector& WindMetresPerSecond, TFunctionRef<void()> EachFrame = [] {})
        {
            FFFXClothWeather Weather;
            Weather.Gravity = Down * Gravity;
            for (double Time = 0.0; Time < Seconds; Time += FrameSeconds)
            {
                Clock += FrameSeconds;
                Weather.Wind = WindMetresPerSecond * (100.0 * (1.0 + GustShare * FMath::PerlinNoise1D(Clock * GustsPerSecond)));
                Solver.Advance(Pose(), 1, Weather);
                EachFrame();
            }
        }

        FVector GetPosition(int32 Point) const { return Solver.GetPosition(Point, Frames, 1.0); }

        FVector Middle(const TArray<int32>& Points) const
        {
            FVector Sum = FVector::ZeroVector;
            for (const int32 Point : Points) Sum += GetPosition(Point);
            return Sum / Points.Num();
        }

        FVector TipFromTop() const { return Middle(Cloth.Bottom) - Middle(Cloth.Top); }
        double AngleFromDownDegrees() const
        {
            const FVector Tip = TipFromTop();
            return FMath::RadiansToDegrees(FMath::Atan2(Tip.Size2D(), -Tip.Z));
        }
    };

    struct FFlight
    {
        double MeanDegrees = 0.0;
        double FlutterDegrees = 0.0;
    };

    // Bot: The tip's mean angle from straight down once settled, and how far it strays from that.
    FFlight Fly(const FHangingCloth& Cloth, const FFFXClothSettings& Settings, const FVector& Wind)
    {
        FHanging Hanging(Cloth, Settings);
        Hanging.Run(SettleSeconds, Wind);
        TArray<double> Angles;
        Hanging.Run(AverageSeconds, Wind, [&] { Angles.Add(Hanging.AngleFromDownDegrees()); });

        FFlight Flight;
        for (const double Angle : Angles) Flight.MeanDegrees += Angle / Angles.Num();
        for (const double Angle : Angles) Flight.FlutterDegrees += FMath::Square(Angle - Flight.MeanDegrees) / Angles.Num();
        Flight.FlutterDegrees = FMath::Sqrt(Flight.FlutterDegrees);
        return Flight;
    }

    // Bot: A small Verlet solver of our own to hold Chaos against, for a one-patch cloth in the patch's frame. It behaves as
    // docs/bot/ffx-cloth-data.md says FFX's cloth does.
    class FReferenceSolver
    {
    public:
        explicit FReferenceSolver(const FFFXClothModel& InModel) : Model(InModel) {}

        // Bot: Where the points go next from their last two places.
        TArray<FVector> Solve(const TArray<FVector>& Before, const TArray<FVector>& Last, const FVector& Push)
        {
            Positions = Last;
            for (int32 Point = 0; Point < Positions.Num(); ++Point) Positions[Point] += (Last[Point] - Before[Point]) * Model.Groups[0].Retention + Push;
            PlacePins();
            for (const FFFXClothLink& Link : Model.Links) Pull(Link);
            PlacePins();
            for (const int32 Collider : Model.Groups[0].Colliders) PushOut(Model.Colliders[Collider]);
            return Positions;
        }

    private:
        void PlacePins()
        {
            for (int32 Point = 0; Point < Positions.Num(); ++Point)
            {
                if (Model.Points[Point].IsPinned()) Positions[Point] = Model.Points[Point].Rest;
            }
        }

        void Pull(const FFFXClothLink& Link)
        {
            const FVector Apart = Positions[Link.B] - Positions[Link.A];
            const double Length = Apart.Size();
            if (Link.Rule == FFFXClothLink::ERule::AtMost && Length <= Link.Length) return;

            const bool bMovesA = !Link.bPullsB && !Model.Points[Link.A].IsPinned(), bMovesB = !Model.Points[Link.B].IsPinned();
            if (!bMovesA && !bMovesB) return;
            const FVector Correction = Apart * ((Length - Link.Length) / (Length * (int32(bMovesA) + int32(bMovesB))));
            if (bMovesA) Positions[Link.A] += Correction;
            if (bMovesB) Positions[Link.B] -= Correction;
        }

        void PushOut(const FFFXClothCollider& Ellipsoid)
        {
            for (int32 Point = 0; Point < Positions.Num(); ++Point)
            {
                if (Model.Points[Point].IsPinned()) continue;
                const FVector Local = Ellipsoid.Local.InverseTransformPosition(Positions[Point]);
                const double Depth = FVector(Local.X / Ellipsoid.Radius, Local.Y / Ellipsoid.Radius, Local.Z / Ellipsoid.HalfLength).Size();
                if (Depth < 1.0) Positions[Point] = Ellipsoid.Local.TransformPosition(Local / Depth);
            }
        }

        const FFFXClothModel& Model;
        TArray<FVector> Positions;
    };

    // Bot: The farthest a frame takes any point from where the reference solver would, while the patch hangs, tips over and
    // back, and runs. Frame by frame, as rounding alone soon parts two runs.
    double FarthestFromReference(FHangingCloth Cloth)
    {
        constexpr int32 TipsAt = 30, TipsBackAt = 60, RunsAt = 90, StopsAt = 120, EndsAt = 180;
        constexpr double RunCentimetresPerFrame = 12.0, RunForFullTrailCentimetres = 17.0, TrailShare = 0.5;
        Cloth.Model.TrailHorizontal = TrailShare;

        // Bot: A lens in front of the cloth, which tips onto it.
        FFFXClothCollider& Lens = Cloth.Model.Colliders.AddDefaulted_GetRef();
        Lens.Shape      = FFFXClothCollider::EShape::Ellipsoid;
        Lens.Local      = FTransform(FQuat::FindBetweenNormals(FVector::ZAxisVector, FVector::XAxisVector), FVector(8.0, 0.0, -35.0));
        Lens.Radius     = 20.0;
        Lens.HalfLength = 2.5;
        Cloth.Model.Groups[0].Colliders.Add(0);

        FFFXClothSettings StillAir;
        StillAir.Drag = StillAir.Lift = 0.0f;
        FHanging Hanging(Cloth, StillAir);
        FReferenceSolver Reference(Cloth.Model);
        TArray<FVector> Before = Hanging.Targets, Last = Hanging.Targets;

        const double FallPerFrame = Gravity * Cloth.Model.Groups[0].GravityScale * FMath::Square(FrameSeconds);
        double Farthest = 0.0;
        for (int32 Frame = 0; Frame < EndsAt; ++Frame)
        {
            Hanging.Down = Frame >= TipsAt && Frame < TipsBackAt ? FVector(0.6, 0.0, -0.8) : -FVector::ZAxisVector;
            const double Run = Frame >= RunsAt && Frame < StopsAt ? RunCentimetresPerFrame : 0.0;
            const FVector Moved(Run, 0.0, 0.0);
            for (FVector& Target : Hanging.Targets) Target += Moved;
            for (FTransform& Collider : Hanging.Colliders) Collider.AddToTranslation(Moved);
            Hanging.Frames[0].AddToTranslation(Moved);
            Hanging.ActorLocation += Moved;
            Hanging.Run(FrameSeconds * 0.5, FVector::ZeroVector);

            const TArray<FVector> Expected = Reference.Solve(Before, Last, Hanging.Down * FallPerFrame - Moved * (FMath::Square(Run / RunForFullTrailCentimetres) * TrailShare));
            Before = Last;
            for (int32 Point = 0; Point < Last.Num(); ++Point)
            {
                Last[Point] = Hanging.GetPosition(Point) - Hanging.Frames[0].GetLocation();
                Farthest = FMath::Max(Farthest, FVector::Dist(Last[Point], Expected[Point]));
            }
        }
        return Farthest;
    }

    // Bot: How deep a ribbon hung through an ellipsoid gets into it, at worst: 1 is its surface, 0 its centre.
    struct FDeepestInEllipsoid
    {
        double Colliding = TNumericLimits<double>::Max();
        double Skipping  = TNumericLimits<double>::Max();
    };

    FDeepestInEllipsoid DeepestInEllipsoid(const FTransform& Ellipsoid, double Radius, double HalfLength, int32 SkippingPoints = 0)
    {
        FHangingCloth Ribbon = MakeRibbon(100.0, 4.0, 16);
        for (int32 Last = 1; Last <= SkippingPoints; ++Last) Ribbon.Model.Points.Last(Last - 1).bSkipsColliders = true;
        FFFXClothCollider& Collider = Ribbon.Model.Colliders.AddDefaulted_GetRef();
        Collider.Shape      = FFFXClothCollider::EShape::Ellipsoid;
        Collider.Local      = Ellipsoid;
        Collider.Radius     = Radius;
        Collider.HalfLength = HalfLength;
        Ribbon.Model.Groups[0].Colliders.Add(0);

        FDeepestInEllipsoid Deepest;
        FHanging Hanging(Ribbon, FFFXClothSettings());
        Hanging.Run(SettleSeconds, FVector::ZeroVector, [&]
        {
            for (int32 Point = 0; Point < Ribbon.Model.Points.Num(); ++Point)
            {
                if (Ribbon.Model.Points[Point].IsPinned()) continue;
                const FVector InEllipsoid = Ellipsoid.InverseTransformPosition(Hanging.GetPosition(Point));
                double& Reached = Ribbon.Model.Points[Point].bSkipsColliders ? Deepest.Skipping : Deepest.Colliding;
                Reached = FMath::Min(Reached, FVector(InEllipsoid.X / Radius, InEllipsoid.Y / Radius, InEllipsoid.Z / HalfLength).Size());
            }
        });
        return Deepest;
    }

    enum class ETrail { Run, Gesture, Battle };

    // Bot: The tip's angle from straight down after a run. In a gesture the actor stands still and only the body part moves.
    double TrailedDegrees(const FHangingCloth& Cloth, const FVector& CentimetresPerFrame, ETrail Trail = ETrail::Run)
    {
        constexpr int32 RunFrames = 120;

        FHanging Hanging(Cloth, FFFXClothSettings());
        Hanging.bInBattle = Trail == ETrail::Battle;
        for (int32 Frame = 1; Frame <= RunFrames; ++Frame)
        {
            const FVector Moved = CentimetresPerFrame * Frame;
            for (int32 Point = 0; Point < Hanging.Targets.Num(); ++Point) Hanging.Targets[Point] = Cloth.Model.Points[Point].Rest + Moved;
            Hanging.Frames[0] = FTransform(Moved);
            if (Trail == ETrail::Run) Hanging.ActorLocation = Moved;
            Hanging.Run(FrameSeconds * 0.5, FVector::ZeroVector);
        }
        return Hanging.AngleFromDownDegrees();
    }

    // Bot: The farthest any point gets from its pins while a battle swing takes them back and forth.
    double FarthestInSwing(const FHangingCloth& Cloth, const FFFXClothSettings& Settings, double CentimetresPerFrame)
    {
        constexpr int32 SwingFrames = 60, TurnsEvery = 4;

        FHanging Hanging(Cloth, Settings);
        Hanging.bInBattle = true;
        FVector Moved = FVector::ZeroVector;
        double Farthest = 0.0;
        for (int32 Frame = 0; Frame < SwingFrames; ++Frame)
        {
            Moved.X += Frame / TurnsEvery % 2 == 0 ? CentimetresPerFrame : -CentimetresPerFrame;
            for (int32 Point = 0; Point < Hanging.Targets.Num(); ++Point) Hanging.Targets[Point] = Cloth.Model.Points[Point].Rest + Moved;
            Hanging.Frames[0] = FTransform(Moved);
            Hanging.Run(FrameSeconds * 0.5, FVector::ZeroVector);
            for (int32 Point = 0; Point < Hanging.Targets.Num(); ++Point)
            {
                const FVector Position = Hanging.GetPosition(Point);
                if (Position.ContainsNaN()) return TNumericLimits<double>::Max();
                Farthest = FMath::Max(Farthest, FVector::Dist(Position, Moved));
            }
        }
        return Farthest;
    }

    const FVector FaceOn(1.0, 0.0, 0.0);
    const FVector EdgeOn(0.0, 1.0, 0.0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXClothNaturalnessTest, "FFXBridge.Cloth.Naturalness",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXClothEllipsoidTest, "FFXBridge.Cloth.StaysOutOfEllipsoid",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFFXClothEllipsoidTest::RunTest(const FString&)
{
    using namespace FFXClothNaturalness;

    struct FCase
    {
        const TCHAR* Name;
        double Radius;
        double HalfLength;
    };

    // Bot: About the lens over Yuna's chest that her earring lies on, and the long ellipsoid over a weapon's grip (w080),
    // beside the ribbon and tipped under it.
    for (const FCase& Case : { FCase{ TEXT("lens"), 35.0, 15.0 }, FCase{ TEXT("long ellipsoid"), 14.4, 28.8 } })
    {
        for (const double TipDegrees : { 90.0, 45.0 })
        {
            const FTransform Ellipsoid(FRotator(TipDegrees, 0.0, 0.0), FVector(10.0, 0.0, -60.0));
            const double Deepest = DeepestInEllipsoid(Ellipsoid, Case.Radius, Case.HalfLength).Colliding;
            AddInfo(FString::Printf(TEXT("[cloth-ellipsoid] %s tipped %.0f deg: deepest %.3f"), Case.Name, TipDegrees, Deepest));
            TestTrue(FString::Printf(TEXT("The ribbon stays out of a %s tipped %.0f degrees"), Case.Name, TipDegrees), Deepest >= 0.99);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXClothSkipTest, "FFXBridge.Cloth.SkipsColliders",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFFXClothSkipTest::RunTest(const FString&)
{
    using namespace FFXClothNaturalness;

    // Bot: A lens around the ribbon's last rows, which skip it while the rows above rest on it.
    const FTransform Lens(FRotator(90.0, 0.0, 0.0), FVector(5.0, 0.0, -90.0));
    const FDeepestInEllipsoid Deepest = DeepestInEllipsoid(Lens, 35.0, 15.0, 8);
    AddInfo(FString::Printf(TEXT("[cloth-lens] colliding points %.3f deep, skipping points %.3f"), Deepest.Colliding, Deepest.Skipping));
    TestTrue(TEXT("The points that collide stay out of the lens"), Deepest.Colliding >= 0.99);
    TestTrue(TEXT("The points that skip colliders hang into the lens"), Deepest.Skipping <= 0.9);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXClothTrailTest, "FFXBridge.Cloth.TrailsTheBody",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFFXClothTrailTest::RunTest(const FString&)
{
    using namespace FFXClothNaturalness;

    // Bot: Running 15 cm a frame, FFX pushes the cloth back by 15 x (15 / 17)^2 x 0.5 cm a frame as it falls 4.
    constexpr double RunCentimetresPerFrame = 15.0;
    constexpr double RunFfxDegrees          = 55.6;
    constexpr double ToleranceDegrees       = 3.0;

    FHangingCloth Ribbon = MakeRibbon(50.0, 4.0, 4);
    Ribbon.Model.Groups[0].Retention = 0.5;
    Ribbon.Model.TrailVertical       = 1.0;
    Ribbon.Model.TrailHorizontal     = 0.5;
    for (const FVector& Direction : { FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0) })
    {
        const double Degrees = TrailedDegrees(Ribbon, Direction * RunCentimetresPerFrame);
        AddInfo(FString::Printf(TEXT("[cloth-trail] along %s: %.1f deg"), *Direction.ToString(), Degrees));
        TestTrue(FString::Printf(TEXT("The ribbon trails a run along %s as far as FFX's"), *Direction.ToString()), FMath::Abs(Degrees - RunFfxDegrees) <= ToleranceDegrees);
    }
    TestTrue(TEXT("The ribbon hangs straight under a standing body"), TrailedDegrees(Ribbon, FVector::ZeroVector) <= 1.0);

    // Bot: FFX drops cloth straight down once its part moves too fast: 3 cm a frame on a standing actor, 34 on a running one.
    const FVector Run(RunCentimetresPerFrame, 0.0, 0.0);
    TestTrue(TEXT("The ribbon hangs straight through a standing actor's fast gesture"), TrailedDegrees(Ribbon, Run, ETrail::Gesture) <= 1.0);
    TestTrue(TEXT("The ribbon hangs straight on a field actor moving past 34 cm a frame"), TrailedDegrees(Ribbon, Run * 2.5) <= 1.0);

    // Bot: In battle the same move trails whoever makes it, and only as hard as the actor's limit lets it: 15 x 0.4 x 0.5.
    constexpr double LimitedFfxDegrees = 36.9;
    const double InBattle = TrailedDegrees(Ribbon, Run, ETrail::Battle);
    Ribbon.Model.TrailLimit = 0.4;
    const double Limited = TrailedDegrees(Ribbon, Run, ETrail::Battle);
    AddInfo(FString::Printf(TEXT("[cloth-trail] in battle %.1f deg, limited %.1f"), InBattle, Limited));
    TestTrue(TEXT("The ribbon trails a battle move as far as FFX's"), FMath::Abs(InBattle - RunFfxDegrees) <= ToleranceDegrees);
    TestTrue(TEXT("The ribbon trails a limited battle move as far as FFX's"), FMath::Abs(Limited - LimitedFfxDegrees) <= ToleranceDegrees);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXClothFloorTest, "FFXBridge.Cloth.RestsOnFloor",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFFXClothFloorTest::RunTest(const FString&)
{
    using namespace FFXClothNaturalness;

    constexpr double Floor = -60.0;
    const FHangingCloth Ribbon = MakeRibbon(100.0, 4.0, 16);
    FHanging Hanging(Ribbon, FFFXClothSettings());
    Hanging.FloorHeight = Floor;
    Hanging.Run(SettleSeconds, FVector::ZeroVector);

    double Lowest = 0.0;
    for (int32 Point = 0; Point < Hanging.Targets.Num(); ++Point) Lowest = FMath::Min(Lowest, Hanging.GetPosition(Point).Z);
    AddInfo(FString::Printf(TEXT("[cloth-floor] lowest point %.2f"), Lowest));
    TestTrue(TEXT("The ribbon lies on the floor"), FMath::Abs(Lowest - Floor) <= 1.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXClothSwingTest, "FFXBridge.Cloth.SurvivesFastSwings",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFFXClothSwingTest::RunTest(const FString&)
{
    using namespace FFXClothNaturalness;

    FHangingCloth Ribbon = MakeWeaponRibbon(50.0, 9.0, 8, UsualFfxGravity, 0.9);
    Ribbon.Model.TrailHorizontal = 0.5;
    // Bot: Linked from the tip up, so a pass over the links leaves a hard push in the cloth, as it does in w102's tassel.
    Algo::Reverse(Ribbon.Model.Links);
    for (FFFXClothLink& Link : Ribbon.Model.Links) Link.Rule = FFFXClothLink::ERule::AtMost;
    FFFXClothSettings Airless;
    Airless.Drag = Airless.Lift = 0.0f;
    for (const double CentimetresPerFrame : { 20.0, 60.0, 120.0, 160.0 })
    {
        const double InAir = FarthestInSwing(Ribbon, FFFXClothSettings(), CentimetresPerFrame), WithoutAir = FarthestInSwing(Ribbon, Airless, CentimetresPerFrame);
        AddInfo(FString::Printf(TEXT("[cloth-swing] %.0f cm a frame: %.0f cm from its pins, %.0f without air"), CentimetresPerFrame, InAir, WithoutAir));
        TestTrue(FString::Printf(TEXT("Air never throws the ribbon out in a swing of %.0f cm a frame"), CentimetresPerFrame), InAir <= WithoutAir * 1.5);
    }
    return true;
}

bool FFFXClothNaturalnessTest::RunTest(const FString&)
{
    using namespace FFXClothNaturalness;

    constexpr double ToleranceCentimetres = 0.05;
    for (const FHangingCloth& Cloth : { MakeWeaponRibbon(50.0, 9.0, 2, 200.0, 0.9), MakeWeaponRibbon(55.0, 1.0, 3, 170.0, 0.85) })
    {
        const double Farthest = FarthestFromReference(Cloth);
        AddInfo(FString::Printf(TEXT("[cloth-natural] %s: at most %.3f cm from FFX's"), *Cloth.Name, Farthest));
        TestTrue(FString::Printf(TEXT("%s moves as FFX's solver moves it"), *Cloth.Name), Farthest <= ToleranceCentimetres);
    }

    const TPair<FHangingCloth, double> Cloths[] = { { MakeWeaponRibbon(50.0, 1.0, 3, UsualFfxGravity, 0.9), IntroFfxFlagDegrees },
                                                     { MakeWeaponRibbon(60.0, 2.0, 3, UsualFfxGravity, 0.9), IntroFfxStreamerDegrees } };
    for (const auto& [Cloth, IntroFfxDegrees] : Cloths)
    {
        for (const FVector& Direction : { FaceOn, EdgeOn })
        {
            const FFlight Calm = Fly(Cloth, FFFXClothSettings(), Direction * CalmMetresPerSecond);
            const FFlight Intro = Fly(Cloth, FFFXClothSettings(), Direction * IntroMetresPerSecond);
            AddInfo(FString::Printf(TEXT("[cloth-natural] %s: calm %.1f deg, intro %.1f~%.1f deg"), *Cloth.Name, Calm.MeanDegrees, Intro.MeanDegrees, Intro.FlutterDegrees));
            TestTrue(FString::Printf(TEXT("%s hangs in calm air"), *Cloth.Name), Calm.MeanDegrees <= CalmMostDegrees);
            TestTrue(FString::Printf(TEXT("%s flies as FFX's in the intro's wind"), *Cloth.Name), FMath::Abs(Intro.MeanDegrees - IntroFfxDegrees) <= IntroToleranceDegrees);
            TestTrue(FString::Printf(TEXT("%s flutters in the intro's wind"), *Cloth.Name), Intro.FlutterDegrees >= IntroLeastFlutterDegrees);
        }
    }
    return true;
}

#endif
