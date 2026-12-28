#include "Lighting/FFXRoomLights.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameState/FFXLevelSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Levels/FFXRoomReplacementComponent.h"
#include "Lighting/FFXDisplayLight.h"
#include "Lighting/FFXRoomShadeMap.h"
#include "Lighting/FFXRoomShadingSky.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    // Bot: FFX doubles a point light's colour when it lights a character (DAT_00c496f0), up to 2 (DAT_00c49700).
    constexpr float FfxColourScale = 2.0f;
    constexpr float FfxBrightestLight = 2.0f;

    // Bot: The fog material works in FFX's units.
    constexpr float FfxUnitsPerCentimetre = -1.0f / FFXWorldTransform::PositionScale;

    const TCHAR* FogMaterialPath = TEXT("/Game/Materials/PP_FFXRoomFog.PP_FFXRoomFog");
    const TCHAR* ShadeFunctionPath = TEXT("/Game/Materials/LF_FFXRoomShade.LF_FFXRoomShade");

    // Bot: Far enough that no room's view runs out of its shade.
    constexpr float ShadeReach = 10000000.0f;

    float BrightestOf(const FLinearColor& Colour)
    {
        return FMath::Max3(Colour.R, Colour.G, Colour.B);
    }

    // Bot: ChrLit multiplies a character by max(point light, 1), so a light only adds what its doubled colour has
    // over 1, in UE5's linear light.
    FLinearColor PointLightExcess(const FLinearColor& Colour)
    {
        const FLinearColor Doubled = Colour * FfxColourScale;
        const float Brightest = BrightestOf(Doubled);
        const FLinearColor Capped = Brightest > FfxBrightestLight ? Doubled * (FfxBrightestLight / Brightest) : Doubled;
        const FLinearColor Multiplier = FFXDisplayLight::ToLinear(Capped);
        return FLinearColor(FMath::Max(Multiplier.R - 1.0f, 0.0f), FMath::Max(Multiplier.G - 1.0f, 0.0f), FMath::Max(Multiplier.B - 1.0f, 0.0f));
    }

    bool ShadesAlike(const FFFXLevelLighting& A, const FFFXLevelLighting& B)
    {
        return A.Rig == B.Rig && A.Ambient == B.Ambient;
    }

    // Bot: Whether they differ at most in where the player may walk, which scripts change.
    bool ShadesAlike(const FFFXLevelGround& A, const FFFXLevelGround& B)
    {
        if (A.bShaded != B.bShaded || A.Triangles.Num() != B.Triangles.Num()) return false;

        for (int32 Index = 0; Index < A.Triangles.Num(); ++Index)
        {
            const FFFXGroundTriangle& Left = A.Triangles[Index];
            const FFFXGroundTriangle& Right = B.Triangles[Index];
            if (Left.A != Right.A || Left.B != Right.B || Left.C != Right.C) return false;
            if (Left.LightA != Right.LightA || Left.LightB != Right.LightB || Left.LightC != Right.LightC) return false;
        }
        return true;
    }

    FLinearColor HueOf(const FLinearColor& Colour)
    {
        const float Brightest = BrightestOf(Colour);
        return Brightest > 0.0f ? Colour / Brightest : FLinearColor::Black;
    }
}

AFFXRoomLights::AFFXRoomLights()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bTickEvenWhenPaused = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    Replacement = CreateDefaultSubobject<UFFXRoomReplacementComponent>(TEXT("Replacement"));
    Replacement->RoomParts = { EFFXRoomPart::Lighting };

    Shading = CreateDefaultSubobject<USkyLightComponent>(TEXT("Shading"));
    Shading->SetupAttachment(RootComponent);
    Shading->SetMobility(EComponentMobility::Movable);
    Shading->SourceType = SLS_SpecifiedCubemap;
    Shading->bLowerHemisphereIsBlack = false;
    Shading->Intensity = 1.0f;

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(KeyColours); ++Index)
    {
        UDirectionalLightComponent* Key = CreateDefaultSubobject<UDirectionalLightComponent>(*FString::Printf(TEXT("Key%d"), Index));
        Key->SetupAttachment(RootComponent);
        Key->SetMobility(EComponentMobility::Movable);
        Key->bAtmosphereSunLight = false;
        Key->Intensity = 0.0f;
        Key->LightFunctionFadeDistance = ShadeReach;
        Key->DisabledBrightness = 1.0f;
        KeyLights.Add(Key);
    }

    CharacterLook = CreateDefaultSubobject<UPostProcessComponent>(TEXT("CharacterLook"));
    CharacterLook->SetupAttachment(RootComponent);
    CharacterLook->bUnbound = true;
    CharacterLook->Priority = 1000.0f;
    FPostProcessSettings& Settings = CharacterLook->Settings;
    // Bot: FFX puts texture x light on screen as is; the filmic curve's toe and shoulder would darken and flatten it.
    Settings.bOverride_ToneCurveAmount = true;
    Settings.ToneCurveAmount = 0.0f;
}

void AFFXRoomLights::BeginPlay()
{
    Super::BeginPlay();

    // Bot: BeginPlay runs again each time the room level is shown after a battle; the fog and shade made the first time
    // stay set.
    if (Fog) return;

    if (UMaterialInterface* ShadeMaterial = LoadObject<UMaterialInterface>(nullptr, ShadeFunctionPath))
    {
        ShadeFunction = UMaterialInstanceDynamic::Create(ShadeMaterial, this);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [room-lights] no %s; FFX's walkmesh shade goes unshown (run ue5-tools/generate_room_shade_light_function.py)"), ShadeFunctionPath);
    }

    UMaterialInterface* FogMaterial = LoadObject<UMaterialInterface>(nullptr, FogMaterialPath);
    if (!FogMaterial)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [room-lights] no %s; replacements go unfogged (run ue5-tools/generate_room_fog_material.py)"), FogMaterialPath);
        return;
    }
    Fog = UMaterialInstanceDynamic::Create(FogMaterial, this);
    CharacterLook->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, Fog));
}

void AFFXRoomLights::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    // Bot: Until FFX publishes a rig, and always in the editor, where nothing ticks, the room is lit evenly at FFX's
    // white, so a surface shows its own colour.
    if (!ShadingSky)
    {
        FFFXLevelLighting EvenWhite;
        EvenWhite.Ambient = FLinearColor::White;
        ApplyRig(EvenWhite);
    }
    ApplyBrightness();
}

void AFFXRoomLights::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const UFFXLevelSubsystem& Level = *GetWorld()->GetSubsystem<UFFXLevelSubsystem>();

    const bool bShadeChanged = FollowGround(Level);
    const bool bLightingChanged = LightingRevision != Level.GetLightingRevision();
    if (bLightingChanged)
    {
        LightingRevision = Level.GetLightingRevision();
        Lit = Level.GetLighting();
        if (!ShadingSky || !ShadesAlike(Lit, Shaded)) ApplyRig(Lit);
        ApplyFog(Lit.Fog);
    }
    if (bShadeChanged || bLightingChanged) ApplyBrightness();
}

bool AFFXRoomLights::FollowGround(const UFFXLevelSubsystem& Level)
{
    if (GroundRevision == Level.GetGroundRevision()) return false;

    GroundRevision = Level.GetGroundRevision();
    const FFFXLevelGround& Ground = Level.GetGround();
    const bool bShadeChanged = !ShadesAlike(Ground, ShownGround);
    if (bShadeChanged) ApplyShade(Ground);
    ShownGround = Ground;
    return bShadeChanged;
}

void AFFXRoomLights::ApplyBrightness()
{
    Shading->SetIntensity(MeanShadeLight * Brightness);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(KeyColours); ++Index)
    {
        KeyLights[Index]->SetIntensity(BrightestOf(KeyColours[Index]) * Brightness * UE_PI);
    }
    ApplyPointLights(Lit.PointLights, MeanShadeLight);
}

void AFFXRoomLights::ApplyShade(const FFFXLevelGround& Ground)
{
    UMaterialInterface* KeyFunction = nullptr;
    MeanShadeLight = 1.0f;
    if (ShadeFunction && Ground.bShaded)
    {
        const FFFXRoomShadeMap Map = FFXRoomShadeMap::Create(Ground.Triangles);
        ShadeTexture = Map.Texture;
        ShadeFunction->SetTextureParameterValue(TEXT("Shade"), ShadeTexture);
        ShadeFunction->SetVectorParameterValue(TEXT("ShadeOrigin"), FLinearColor(Map.Origin.X, Map.Origin.Y, 0.0f));
        ShadeFunction->SetVectorParameterValue(TEXT("ShadeSize"), FLinearColor(Map.Size.X, Map.Size.Y, 1.0f));
        KeyFunction = ShadeFunction;
        MeanShadeLight = Map.MeanLight;
    }
    for (UDirectionalLightComponent* Key : KeyLights)
    {
        Key->SetLightFunctionMaterial(KeyFunction);
    }
}

void AFFXRoomLights::ApplyRig(const FFFXLevelLighting& Lighting)
{
    const FFFXRoomShading RoomShading = FFXRoomShadingSky::Create(Lighting);
    ShadingSky = RoomShading.Sky;
    Shading->SetCubemap(ShadingSky);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(KeyColours); ++Index)
    {
        const FFFXKeyLight& Key = RoomShading.Keys[Index];
        UDirectionalLightComponent* KeyLight = KeyLights[Index];
        KeyLight->SetWorldRotation((-Key.TowardLight).Rotation());
        KeyLight->SetLightColor(HueOf(Key.Colour));
        KeyColours[Index] = Key.Colour;
    }
    // Bot: One shadow, as a key light throws and its fills don't. FFX lights characters from below too, and a floor
    // would shadow a light from under it completely, so it goes to the brightest key from above.
    int32 ShadowingKey = INDEX_NONE;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(KeyColours); ++Index)
    {
        const bool bFromAbove = RoomShading.Keys[Index].TowardLight.Z > 0.0;
        if (bFromAbove && (ShadowingKey == INDEX_NONE || BrightestOf(KeyColours[Index]) > BrightestOf(KeyColours[ShadowingKey])))
        {
            ShadowingKey = Index;
        }
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(KeyColours); ++Index)
    {
        KeyLights[Index]->SetCastShadows(Index == ShadowingKey);
    }
    // Bot: UE5 lights translucency, water and volumetric fog with one directional light: the brightest key.
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(KeyColours); ++Index)
    {
        int32 Outshines = 0;
        for (int32 Other = 0; Other < UE_ARRAY_COUNT(KeyColours); ++Other)
        {
            const float Mine = BrightestOf(KeyColours[Index]);
            const float Theirs = BrightestOf(KeyColours[Other]);
            if (Mine > Theirs || (Mine == Theirs && Index < Other)) ++Outshines;
        }
        KeyLights[Index]->SetForwardShadingPriority(Outshines);
    }
    // Bot: A new cubemap alone leaves the sky light lighting with its last capture.
    Shading->RecaptureSky();
    Shaded = Lighting;
}

void AFFXRoomLights::ApplyFog(const FFFXLevelFog& RoomFog)
{
    if (!Fog) return;

    Fog->SetVectorParameterValue(TEXT("FogColour"), RoomFog.Colour);
    Fog->SetScalarParameterValue(TEXT("FogNear"), RoomFog.Near * FfxUnitsPerCentimetre);
    Fog->SetScalarParameterValue(TEXT("FogFar"), RoomFog.Far * FfxUnitsPerCentimetre);
    Fog->SetScalarParameterValue(TEXT("FogCurve"), RoomFog.Curve);
    Fog->SetScalarParameterValue(TEXT("FogLimit"), RoomFog.Limit);
}

void AFFXRoomLights::ApplyPointLights(const TArray<FFFXLevelLight>& RoomLights, float ShadeLight)
{
    for (int32 Index = 0; Index < RoomLights.Num(); ++Index)
    {
        const FFFXLevelLight& RoomLight = RoomLights[Index];
        UPointLightComponent* Light = PointLightAt(Index);

        Light->SetWorldLocation(RoomLight.Location);
        const FLinearColor Excess = PointLightExcess(RoomLight.Colour);
        Light->SetLightColor(HueOf(Excess));
        Light->SetIntensity(BrightestOf(Excess) * ShadeLight * Brightness * UE_PI);
        Light->SetAttenuationRadius(RoomLight.Radius);

        // Bot: UE5 weights (1 - (d/R)^2) ^ exponent, FFX 1 - (d/R) ^ falloff: equal at FFX's usual falloff 2, nearest
        // otherwise.
        Light->SetLightFalloffExponent(RoomLight.FalloffExponent * 0.5f);
        Light->SetVisibility(true);
    }

    for (int32 Index = RoomLights.Num(); Index < PointLights.Num(); ++Index)
    {
        PointLights[Index]->SetVisibility(false);
    }
}

UPointLightComponent* AFFXRoomLights::PointLightAt(int32 Index)
{
    while (PointLights.Num() <= Index)
    {
        UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
        Light->SetMobility(EComponentMobility::Movable);
        Light->bUseInverseSquaredFalloff = false;
        Light->SetupAttachment(RootComponent);
        Light->RegisterComponent();
        PointLights.Add(Light);
    }
    return PointLights[Index];
}
