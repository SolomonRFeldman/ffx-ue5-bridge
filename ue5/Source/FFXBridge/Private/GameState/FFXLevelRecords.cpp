#include "GameState/FFXLevelRecords.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXLevelRecords)

namespace
{
    // Bot: Wind speed, in m/s, at FFX strength 1. FFX pushes in step with its strength and air pushes in step with its
    // speed squared, so the speed follows the strength's square root. Measured: in the intro (strength 0.4) FFX's
    // Brotherhood flag flies 29 degrees out, as a finely meshed Chaos Cloth copy of it with stock settings and density
    // 0.3 does at 5.6 m/s.
    constexpr float MetresPerSecondAtStrengthOne = 8.8f;

    float CentimetresOf(float FfxUnits)
    {
        return FfxUnits * FMath::Abs(FFXWorldTransform::PositionScale);
    }
}

FFFXLevelGround FFXLevelRecords::ToGround(const FFFXGroundRecord& Record)
{
    const FMatrix FieldToWorld = FFXWorldTransform::FieldPointMatrix();
    TArray<FVector> Points;
    Points.Reserve(Record.Points.Num());
    for (const FVector& Point : Record.Points) Points.Add(FieldToWorld.TransformPosition(Point));

    FFFXLevelGround Ground;
    Ground.bShaded = Record.bShaded;
    Ground.Triangles.Reserve(Record.Triangles.Num());
    for (const FFFXGroundTriangleRecord& Each : Record.Triangles)
    {
        FFFXGroundTriangle& Triangle = Ground.Triangles.AddDefaulted_GetRef();
        Triangle.A = Points[Each.A];
        Triangle.B = Points[Each.B];
        Triangle.C = Points[Each.C];
        Triangle.bWalkable = Each.bWalkable;
        if (!Record.bShaded) continue;

        Triangle.LightA = Each.LitA;
        Triangle.LightB = Each.LitB;
        Triangle.LightC = Each.LitC;
    }
    return Ground;
}

FFFXLevelLighting FFXLevelRecords::ToLighting(const FFFXLightingRecord& Record)
{
    const FMatrix RenderToWorld = FFXWorldTransform::PointMatrix();
    const FMatrix FieldToWorld = FFXWorldTransform::FieldPointMatrix();

    FFFXLevelLighting Lighting;
    for (const FFFXRigLightRecord& Each : Record.Rig)
    {
        FFFXRigLight& Light = Lighting.Rig.AddDefaulted_GetRef();
        Light.Colour = FLinearColor(Each.Colour);
        Light.Direction = RenderToWorld.TransformVector(Each.Direction).GetSafeNormal();
    }
    Lighting.Ambient = FLinearColor(Record.Ambient);

    Lighting.Fog.Colour = FLinearColor(Record.Fog.Colour);
    Lighting.Fog.Near = CentimetresOf(Record.Fog.Near);
    Lighting.Fog.Far = CentimetresOf(Record.Fog.Far);
    Lighting.Fog.Curve = Record.Fog.Curve;
    Lighting.Fog.Limit = Record.Fog.Limit;

    for (const FFFXPointLightRecord& Each : Record.PointLights)
    {
        FFFXLevelLight& Light = Lighting.PointLights.AddDefaulted_GetRef();
        Light.Location = FieldToWorld.TransformPosition(Each.FieldPosition);
        Light.Colour = FLinearColor(Each.Colour);
        Light.Radius = CentimetresOf(Each.Radius);
        Light.FalloffExponent = Each.FalloffExponent;
    }
    return Lighting;
}

// Bot: Conjugated by the axis map, so its mirror cancels and the effect keeps FFX's own scale.
FTransform FFXLevelRecords::ToEffectTransform(const FMatrix& FieldMatrix)
{
    static const FMatrix FieldToWorld = FFXWorldTransform::FieldPointMatrix();
    static const FMatrix WorldToField = FieldToWorld.Inverse();
    return FTransform(WorldToField * FieldMatrix * FieldToWorld);
}

FTransform FFXLevelRecords::ToBoneTransform(const FMatrix& FieldMatrix)
{
    static const FMatrix ComponentToModel = FFXModelBasis::PointMatrix().Inverse();
    return FTransform(ComponentToModel * FieldMatrix * FFXWorldTransform::FieldPointMatrix());
}

FFFXWindState FFXLevelRecords::ToWind(const FFFXWindRecord& Record)
{
    // Bot: As FUN_008450d0 turns the angles into a field-space direction.
    const double Yaw = FMath::DegreesToRadians(Record.YawDegrees);
    const double Pitch = FMath::DegreesToRadians(Record.PitchDegrees);
    const FVector Field(FMath::Sin(Yaw) * FMath::Cos(Pitch), FMath::Sin(Pitch), FMath::Cos(Yaw) * FMath::Cos(Pitch));

    FFFXWindState Wind;
    Wind.Direction = FFXWorldTransform::FieldPointMatrix().TransformVector(Field).GetSafeNormal();
    Wind.Strength = Record.Strength;
    Wind.MetresPerSecond = MetresPerSecondAtStrengthOne * FMath::Sqrt(FMath::Max(Record.Strength, 0.0f));
    return Wind;
}
