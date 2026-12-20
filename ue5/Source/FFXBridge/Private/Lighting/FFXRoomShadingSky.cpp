#include "Lighting/FFXRoomShadingSky.h"

#include "Engine/TextureCube.h"
#include "Lighting/FFXDisplayLight.h"
#include "Lighting/FFXRoomLightsChannel.h"
#include "Math/SHMath.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    constexpr int32 FaceSize = 32;
    constexpr int32 FaceCount = 6;
    constexpr int32 BandCoefficients = 9;

    // Bot: Per SH coefficient, what a cosine lobe passes of sky radiance into irradiance / pi: bands 0-2 pass 1, 2/3, 1/4.
    constexpr float CosineLobe[BandCoefficients] = { 1.0f, 2.0f / 3.0f, 2.0f / 3.0f, 2.0f / 3.0f, 0.25f, 0.25f, 0.25f, 0.25f, 0.25f };

    struct FTowardLight
    {
        FVector Direction;
        FLinearColor Colour;
    };

    struct FTexel
    {
        FVector Normal;
        float SolidAngle;
    };

    // Bot: D3D's cube face layout, which UE5 samples with world directions. S runs right and T down across a face.
    FVector DirectionOf(int32 Face, float S, float T)
    {
        switch (Face)
        {
        case 0:  return FVector(1.0f, -T, -S);
        case 1:  return FVector(-1.0f, -T, S);
        case 2:  return FVector(S, 1.0f, T);
        case 3:  return FVector(S, -1.0f, -T);
        case 4:  return FVector(S, -T, 1.0f);
        default: return FVector(-S, -T, -1.0f);
        }
    }

    TArray<FTexel> CubeTexels()
    {
        TArray<FTexel> Texels;
        Texels.Reserve(FaceCount * FaceSize * FaceSize);
        const float TexelArea = FMath::Square(2.0f / FaceSize);
        for (int32 Face = 0; Face < FaceCount; ++Face)
        {
            for (int32 Y = 0; Y < FaceSize; ++Y)
            {
                for (int32 X = 0; X < FaceSize; ++X)
                {
                    const float S = (X + 0.5f) / FaceSize * 2.0f - 1.0f;
                    const float T = (Y + 0.5f) / FaceSize * 2.0f - 1.0f;
                    const float SolidAngle = TexelArea / FMath::Pow(1.0f + S * S + T * T, 1.5f);
                    Texels.Add({ DirectionOf(Face, S, T).GetSafeNormal(), SolidAngle });
                }
            }
        }
        return Texels;
    }

    // Bot: PhyreChrLitShader's light on a surface facing Normal: ambient plus each light's ((n.l + 1) / 2)^2.
    FLinearColor FfxLightOn(const FVector& Normal, const FLinearColor& Ambient, const TArray<FTowardLight>& Lights)
    {
        FLinearColor Light = Ambient;
        for (const FTowardLight& Toward : Lights)
        {
            const float HalfLambert = FVector::DotProduct(Normal, Toward.Direction) * 0.5f + 0.5f;
            Light += Toward.Colour * (HalfLambert * HalfLambert);
        }
        return Light;
    }

    float LambertOf(const FVector& Normal, const FVector& TowardLight)
    {
        return FMath::Max(FVector::DotProduct(Normal, TowardLight), 0.0f);
    }

    // Bot: The largest share of each rig light's own linear light that Lambert key lights can carry while every
    // surface still gets at least that much from FFX's whole rig, so the sky's remainder is never negative.
    float KeyShareFor(const TArray<FTexel>& Texels, const TArray<FLinearColor>& WantedLight, const TArray<FTowardLight>& Lights)
    {
        float Share = 1.0f;
        for (int32 Index = 0; Index < Texels.Num(); ++Index)
        {
            FLinearColor KeyLight = FLinearColor::Black;
            for (const FTowardLight& Toward : Lights)
            {
                KeyLight += FFXDisplayLight::ToLinear(Toward.Colour) * LambertOf(Texels[Index].Normal, Toward.Direction);
            }
            const FLinearColor& Wanted = WantedLight[Index];
            if (KeyLight.R > UE_KINDA_SMALL_NUMBER) Share = FMath::Min(Share, Wanted.R / KeyLight.R);
            if (KeyLight.G > UE_KINDA_SMALL_NUMBER) Share = FMath::Min(Share, Wanted.G / KeyLight.G);
            if (KeyLight.B > UE_KINDA_SMALL_NUMBER) Share = FMath::Min(Share, Wanted.B / KeyLight.B);
        }
        return Share;
    }

    // Bot: The sky radiance whose cosine-weighted light on each surface is the wanted light, through the three SH bands
    // UE5's sky light keeps: project the wanted light, then divide each band by what the cosine lobe passes of it.
    TArray<FLinearColor> SkyRadianceFor(const TArray<FTexel>& Texels, const TArray<FLinearColor>& WantedLight)
    {
        FLinearColor Coefficients[BandCoefficients] = {};
        for (int32 Index = 0; Index < Texels.Num(); ++Index)
        {
            const TSHVector<3> Basis = TSHVector<3>::SHBasisFunction(Texels[Index].Normal);
            for (int32 Coefficient = 0; Coefficient < BandCoefficients; ++Coefficient)
            {
                Coefficients[Coefficient] += WantedLight[Index] * (Basis.V[Coefficient] * Texels[Index].SolidAngle);
            }
        }
        for (int32 Coefficient = 0; Coefficient < BandCoefficients; ++Coefficient)
        {
            Coefficients[Coefficient] /= CosineLobe[Coefficient];
        }

        TArray<FLinearColor> Radiance;
        Radiance.Reserve(Texels.Num());
        for (const FTexel& Texel : Texels)
        {
            const TSHVector<3> Basis = TSHVector<3>::SHBasisFunction(Texel.Normal);
            FLinearColor Sum = FLinearColor::Transparent;
            for (int32 Coefficient = 0; Coefficient < BandCoefficients; ++Coefficient)
            {
                Sum += Coefficients[Coefficient] * Basis.V[Coefficient];
            }
            Sum.A = 1.0f;
            Radiance.Add(Sum);
        }
        return Radiance;
    }
}

FFFXRoomShading FFXRoomShadingSky::Create(const FFFXRoomLighting& Lighting)
{
    const FMatrix RenderToWorld = FFXWorldTransform::PointMatrix();
    TArray<FTowardLight> Lights;
    for (const FFFXRigLight& RigLight : Lighting.Rig)
    {
        Lights.Add({ -RenderToWorld.TransformVector(RigLight.RenderDirection).GetSafeNormal(), RigLight.Colour });
    }

    const TArray<FTexel> Texels = CubeTexels();
    TArray<FLinearColor> WantedLight;
    WantedLight.Reserve(Texels.Num());
    for (const FTexel& Texel : Texels)
    {
        // Bot: ChrLit's min(.., 1) caps the lit colour, not the light: UE5's display caps it the same way.
        WantedLight.Add(FFXDisplayLight::ToLinear(FfxLightOn(Texel.Normal, Lighting.Ambient, Lights)));
    }

    FFFXRoomShading Shading;
    const float KeyShare = KeyShareFor(Texels, WantedLight, Lights);
    for (int32 Index = 0; Index < Lights.Num(); ++Index)
    {
        Shading.Keys[Index] = { Lights[Index].Direction, FFXDisplayLight::ToLinear(Lights[Index].Colour) * KeyShare };
    }
    for (int32 Index = 0; Index < Texels.Num(); ++Index)
    {
        for (const FFFXKeyLight& Key : Shading.Keys)
        {
            WantedLight[Index] -= Key.Colour * LambertOf(Texels[Index].Normal, Key.TowardLight);
        }
    }
    const TArray<FLinearColor> Radiance = SkyRadianceFor(Texels, WantedLight);

    UTextureCube* Sky = UTextureCube::CreateTransient(FaceSize, FaceSize, PF_FloatRGBA,
        MakeUniqueObjectName(GetTransientPackage(), UTextureCube::StaticClass(), TEXT("FFXRoomShadingSky")));
    FByteBulkData& Faces = Sky->GetPlatformData()->Mips[0].BulkData;
    FFloat16Color* Texel = static_cast<FFloat16Color*>(Faces.Lock(LOCK_READ_WRITE));
    for (const FLinearColor& TexelRadiance : Radiance)
    {
        *Texel++ = FFloat16Color(TexelRadiance);
    }
    Faces.Unlock();
    Sky->UpdateResource();
    Shading.Sky = Sky;
    return Shading;
}
