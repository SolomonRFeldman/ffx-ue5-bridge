#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Realization/Cloth/FFXClothModel.h"
#include "Realization/Cloth/FFXClothModelBuilder.h"
#include "Realization/Cloth/FFXClothSolver.h"
#include "Realization/FFXClothSettings.h"

// Bot: How realized cloth hangs, swings and flies. A hanging ribbon of any size or mesh swings with a pendulum's period,
// about 5.2 sqrt(L/g), and a narrow one flies as FFX's weapon cloth does in the intro's wind.
namespace FFXClothNaturalness
{
    constexpr double FrameSeconds      = 1.0 / 60.0;
    constexpr double Gravity           = 980.0;
    constexpr double SettleSeconds     = 8.0;
    constexpr double AverageSeconds    = 4.0;
    constexpr double SwingSeconds      = 6.0;
    constexpr double SwingStartDegrees = 30.0;

    // Bot: A hanging chain's first mode, 2 pi / 1.2024; a stiff rod's is 5.13, so any ribbon lies near.
    constexpr double PendulumPeriodPerRootLengthOverG = 5.23;
    constexpr double PeriodTolerance                  = 0.12;

    // Bot: In the intro FFX's wind is 0.4, which the room's wind makes 5.6 m/s; there FFX's Brotherhood flies 29 degrees
    // out (its flag 29, its streamer 32) and strays about 6.
    constexpr double CalmMetresPerSecond       = 1.0;
    constexpr double CalmMostDegrees           = 10.0;
    constexpr double IntroMetresPerSecond      = 5.6;
    constexpr double IntroFfxDegrees           = 29.0;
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

    FHangingCloth Link(FString Name, TArray<FFFXClothPoint> Points, const TArray<uint32>& Indices, TArray<int32> Top, TArray<int32> Bottom)
    {
        FHangingCloth Cloth{ MoveTemp(Name), {}, MoveTemp(Top), MoveTemp(Bottom) };
        Cloth.Model.Points = MoveTemp(Points);
        TArray<int32> PointByVertex;
        for (int32 Point = 0; Point < Cloth.Model.Points.Num(); ++Point) PointByVertex.Add(Point);
        FFXClothModelBuilder::Link(Cloth.Model, Indices, PointByVertex);
        return Cloth;
    }

    FFFXClothPoint MakePoint(const FVector& Rest, bool bPinned, int32 Index)
    {
        FFFXClothPoint Point;
        Point.Rest = Rest;
        Point.Bone = bPinned ? INDEX_NONE : Index;
        return Point;
    }

    // Bot: Pinned along its top edge, hanging Tilt degrees from straight down, its face toward X.
    FHangingCloth MakeRibbon(double Length, double Width, int32 Rows, double TiltDegrees = 0.0)
    {
        const double Tilt = FMath::DegreesToRadians(TiltDegrees);
        const FVector Down(FMath::Sin(Tilt), 0.0, -FMath::Cos(Tilt));
        TArray<FFFXClothPoint> Points;
        for (int32 Row = 0; Row <= Rows; ++Row)
        {
            for (int32 Side = 0; Side < 2; ++Side) Points.Add(MakePoint(Down * (Length * Row / Rows) + FVector(0.0, Width * Side, 0.0), Row == 0, Points.Num()));
        }

        TArray<uint32> Indices;
        for (int32 Row = 0; Row < Rows; ++Row)
        {
            const uint32 TopLeft = Row * 2, TopRight = TopLeft + 1, BottomLeft = TopLeft + 2, BottomRight = TopLeft + 3;
            Indices.Append({ TopLeft, BottomLeft, TopRight, TopRight, BottomLeft, BottomRight });
        }
        return Link(FString::Printf(TEXT("%3.0fx%2.0f cm, %2d rows"), Length, Width, Rows), MoveTemp(Points), Indices, { 0, 1 }, { Rows * 2, Rows * 2 + 1 });
    }

    struct FHanging
    {
        const FHangingCloth& Cloth;
        FFFXClothSettings Settings;
        FFFXClothSolver Solver;
        TArray<FVector> Targets;

        FHanging(const FHangingCloth& InCloth, const FFFXClothSettings& InSettings)
            : Cloth(InCloth)
            , Settings(InSettings)
            , Solver(Cloth.Model, Settings)
        {
            for (const FFFXClothPoint& Point : Cloth.Model.Points) Targets.Add(Point.Rest);
            Solver.Advance(Targets, 1.0, FrameSeconds, {});
        }

        void Run(double Seconds, const FVector& WindMetresPerSecond, TFunctionRef<void()> EachFrame = [] {})
        {
            FFFXClothWeather Weather;
            Weather.Gravity = FVector(0.0, 0.0, -Gravity);
            Weather.Wind    = WindMetresPerSecond * 100.0;
            for (double Time = 0.0; Time < Seconds; Time += FrameSeconds)
            {
                Solver.Advance(Targets, 1.0, FrameSeconds, Weather);
                EachFrame();
            }
        }

        FVector Middle(const TArray<int32>& Points) const
        {
            FVector Sum = FVector::ZeroVector;
            for (const int32 Point : Points) Sum += Solver.GetPosition(Point);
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

    // Bot: Twice the mean time between the tip's crossings of straight down.
    double SwingPeriodSeconds(const FHangingCloth& Cloth)
    {
        FHanging Hanging(Cloth, FFFXClothSettings());
        TArray<double> Crossings;
        double LastX = Hanging.TipFromTop().X, Time = 0.0;
        Hanging.Run(SwingSeconds, FVector::ZeroVector, [&]
        {
            Time += FrameSeconds;
            const double X = Hanging.TipFromTop().X;
            if (FMath::Sign(X) != FMath::Sign(LastX)) Crossings.Add(Time);
            LastX = X;
        });
        if (Crossings.Num() < 3) return 0.0;
        return 2.0 * (Crossings.Last() - Crossings[0]) / (Crossings.Num() - 1);
    }

    const FVector FaceOn(1.0, 0.0, 0.0);
    const FVector EdgeOn(0.0, 1.0, 0.0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXClothNaturalnessTest, "FFXBridge.Cloth.Naturalness",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFFXClothNaturalnessTest::RunTest(const FString&)
{
    using namespace FFXClothNaturalness;

    TArray<FHangingCloth> Ribbons;
    for (const double Length : { 25.0, 100.0 })
    {
        for (const double Width : { 4.0, 15.0 })
        {
            for (const int32 Rows : { 2, 4, 16 }) Ribbons.Add(MakeRibbon(Length, Width, Rows));
        }
    }

    for (const FHangingCloth& Ribbon : Ribbons)
    {
        const double Length = -Ribbon.Model.Points.Last().Rest.Z;
        const FHangingCloth Tilted = MakeRibbon(Length, Ribbon.Model.Points[1].Rest.Y, (Ribbon.Model.Points.Num() - 2) / 2, SwingStartDegrees);
        const double PerRoot = SwingPeriodSeconds(Tilted) / FMath::Sqrt(Length / Gravity);
        AddInfo(FString::Printf(TEXT("[cloth-natural] swing %s: %.2f sqrt(L/g)"), *Ribbon.Name, PerRoot));
        TestTrue(FString::Printf(TEXT("%s swings like a pendulum"), *Ribbon.Name), FMath::Abs(PerRoot / PendulumPeriodPerRootLengthOverG - 1.0) <= PeriodTolerance);
    }

    const FHangingCloth Cloths[] = { MakeRibbon(50.0, 1.0, 3), MakeRibbon(60.0, 2.0, 3) };
    for (const FHangingCloth& Cloth : Cloths)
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
