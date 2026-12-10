#include "Lighting/FFXRoomShadeMap.h"

#include "Engine/Texture2D.h"
#include "Lighting/FFXDisplayLight.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    constexpr double FinestTexelSize = 25.0;
    constexpr int32  MinTexels = 16;
    constexpr int32  MaxTexels = 2048;

    struct FShadeRaster
    {
        int32 Width = 0;
        int32 Height = 0;
        double TexelSize = FinestTexelSize;
        FVector2D Origin;
        TArray<float> Lit;
        TArray<double> Elevation;
        TArray<bool> Painted;

        int32 IndexOf(int32 X, int32 Y) const { return Y * Width + X; }
        FVector2D CentreOf(int32 X, int32 Y) const { return Origin + FVector2D(X + 0.5, Y + 0.5) * TexelSize; }
    };

    struct FWorldTriangle
    {
        FVector Corners[3];
        float Lit[3];
    };

    TArray<FWorldTriangle> ToWorld(const TArray<FFFXShadedTriangle>& Triangles)
    {
        const FMatrix FieldToWorld = FFXWorldTransform::FieldPointMatrix();
        TArray<FWorldTriangle> World;
        World.Reserve(Triangles.Num());
        for (const FFFXShadedTriangle& Triangle : Triangles)
        {
            FWorldTriangle& Out = World.AddDefaulted_GetRef();
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                Out.Corners[Corner] = FieldToWorld.TransformPosition(Triangle.FieldCorners[Corner]);
                Out.Lit[Corner] = Triangle.Lit[Corner];
            }
        }
        return World;
    }

    void Rasterize(const FWorldTriangle& Triangle, FShadeRaster& Raster)
    {
        const FVector2D A(Triangle.Corners[0]), B(Triangle.Corners[1]), C(Triangle.Corners[2]);
        const double Area = FVector2D::CrossProduct(B - A, C - A);
        if (FMath::Abs(Area) < UE_KINDA_SMALL_NUMBER) return;

        const FBox2D Bounds(TArray<FVector2D>{ A, B, C });
        const int32 MinX = FMath::Max(FMath::FloorToInt32((Bounds.Min.X - Raster.Origin.X) / Raster.TexelSize), 0);
        const int32 MinY = FMath::Max(FMath::FloorToInt32((Bounds.Min.Y - Raster.Origin.Y) / Raster.TexelSize), 0);
        const int32 MaxX = FMath::Min(FMath::CeilToInt32((Bounds.Max.X - Raster.Origin.X) / Raster.TexelSize), Raster.Width - 1);
        const int32 MaxY = FMath::Min(FMath::CeilToInt32((Bounds.Max.Y - Raster.Origin.Y) / Raster.TexelSize), Raster.Height - 1);

        for (int32 Y = MinY; Y <= MaxY; ++Y)
        {
            for (int32 X = MinX; X <= MaxX; ++X)
            {
                const FVector2D P = Raster.CentreOf(X, Y);
                const double WeightA = FVector2D::CrossProduct(B - P, C - P) / Area;
                const double WeightB = FVector2D::CrossProduct(C - P, A - P) / Area;
                const double WeightC = 1.0 - WeightA - WeightB;
                if (WeightA < 0.0 || WeightB < 0.0 || WeightC < 0.0) continue;

                const double Elevation = WeightA * Triangle.Corners[0].Z + WeightB * Triangle.Corners[1].Z + WeightC * Triangle.Corners[2].Z;
                const int32 Index = Raster.IndexOf(X, Y);
                if (Raster.Painted[Index] && Raster.Elevation[Index] >= Elevation) continue;

                Raster.Painted[Index] = true;
                Raster.Elevation[Index] = Elevation;
                Raster.Lit[Index] = static_cast<float>(WeightA * Triangle.Lit[0] + WeightB * Triangle.Lit[1] + WeightC * Triangle.Lit[2]);
            }
        }
    }

    // Bot: Gives every unpainted texel the shade of its nearest painted one, so light past the walkmesh's edge carries
    // on as it was at the edge.
    void SpreadPastEdges(FShadeRaster& Raster)
    {
        TArray<int32> Frontier;
        TArray<bool> Reached = Raster.Painted;
        for (int32 Index = 0; Index < Reached.Num(); ++Index)
        {
            if (Reached[Index]) Frontier.Add(Index);
        }
        for (int32 Next = 0; Next < Frontier.Num(); ++Next)
        {
            const int32 Index = Frontier[Next];
            const int32 X = Index % Raster.Width;
            const int32 Y = Index / Raster.Width;
            const FIntPoint Neighbours[] = { { X - 1, Y }, { X + 1, Y }, { X, Y - 1 }, { X, Y + 1 } };
            for (const FIntPoint& Neighbour : Neighbours)
            {
                if (Neighbour.X < 0 || Neighbour.Y < 0 || Neighbour.X >= Raster.Width || Neighbour.Y >= Raster.Height) continue;
                const int32 NeighbourIndex = Raster.IndexOf(Neighbour.X, Neighbour.Y);
                if (Reached[NeighbourIndex]) continue;
                Reached[NeighbourIndex] = true;
                Raster.Lit[NeighbourIndex] = Raster.Lit[Index];
                Frontier.Add(NeighbourIndex);
            }
        }
    }

    UTexture2D* ToTexture(const FShadeRaster& Raster)
    {
        UTexture2D* Texture = UTexture2D::CreateTransient(Raster.Width, Raster.Height, PF_G8,
            MakeUniqueObjectName(GetTransientPackage(), UTexture2D::StaticClass(), TEXT("FFXRoomShade")));
        Texture->SRGB = false;
        Texture->Filter = TF_Bilinear;
        Texture->AddressX = TA_Clamp;
        Texture->AddressY = TA_Clamp;
        FByteBulkData& Texels = Texture->GetPlatformData()->Mips[0].BulkData;
        uint8* Texel = static_cast<uint8*>(Texels.Lock(LOCK_READ_WRITE));
        for (const float Lit : Raster.Lit)
        {
            *Texel++ = static_cast<uint8>(FMath::RoundToInt32(FMath::Clamp(Lit, 0.0f, 1.0f) * 255.0f));
        }
        Texels.Unlock();
        Texture->UpdateResource();
        return Texture;
    }
}

FFFXRoomShadeMap FFXRoomShadeMap::Create(const TArray<FFFXShadedTriangle>& Triangles)
{
    const TArray<FWorldTriangle> World = ToWorld(Triangles);
    FBox2D Bounds(ForceInit);
    for (const FWorldTriangle& Triangle : World)
    {
        for (const FVector& Corner : Triangle.Corners) Bounds += FVector2D(Corner);
    }

    FShadeRaster Raster;
    Raster.TexelSize = FMath::Max(FinestTexelSize, Bounds.GetSize().GetMax() / MaxTexels);
    Raster.Width = FMath::Max(FMath::CeilToInt32(Bounds.GetSize().X / Raster.TexelSize), MinTexels);
    Raster.Height = FMath::Max(FMath::CeilToInt32(Bounds.GetSize().Y / Raster.TexelSize), MinTexels);
    Raster.Origin = Bounds.Min;
    Raster.Lit.Init(1.0f, Raster.Width * Raster.Height);
    Raster.Elevation.Init(0.0, Raster.Width * Raster.Height);
    Raster.Painted.Init(false, Raster.Width * Raster.Height);
    for (const FWorldTriangle& Triangle : World) Rasterize(Triangle, Raster);

    double PaintedLight = 0.0;
    int32 PaintedTexels = 0;
    for (int32 Index = 0; Index < Raster.Painted.Num(); ++Index)
    {
        if (!Raster.Painted[Index]) continue;
        PaintedLight += FFXDisplayLight::ToLinear(Raster.Lit[Index]);
        ++PaintedTexels;
    }
    SpreadPastEdges(Raster);

    FFFXRoomShadeMap Map;
    Map.Texture = ToTexture(Raster);
    Map.Origin = Raster.Origin;
    Map.Size = FVector2D(Raster.Width, Raster.Height) * Raster.TexelSize;
    Map.MeanLight = PaintedTexels > 0 ? static_cast<float>(PaintedLight / PaintedTexels) : 1.0f;
    return Map;
}
