#include "SceneCapture/FFXSceneTransparentQuad.h"

#include "Engine/StaticMesh.h"
#include "FFXBridgeComponent.h"
#include "FFXMirrorTexture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SceneCapture/FFXCameraLockedQuad.h"
#include "SceneCapture/FFXDisplayInverse.h"
#include "SceneCapture/FFXSceneMirrorQuad.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const TCHAR* LayerMaterialPath = TEXT("/Game/Materials/M_FFXSceneTransparent.M_FFXSceneTransparent");
    const TCHAR* QuadMeshPath      = TEXT("/Engine/BasicShapes/Plane.Plane");

    // Bot: UE5 sorts translucency per primitive, back to front, lowest priority first.
    constexpr int32 BehindUE5Translucency = -32768;
}

UFFXSceneTransparentQuad::UFFXSceneTransparentQuad()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(QuadMeshPath);
    if (PlaneMesh.Succeeded())
    {
        SetStaticMesh(PlaneMesh.Object);
    }

    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCastShadow(false);
    SetTranslucentSortPriority(BehindUE5Translucency);
    bAffectDynamicIndirectLighting = false;
    bAffectDistanceFieldLighting   = false;
    bVisibleInRayTracing           = false;
}

FBoxSphereBounds UFFXSceneTransparentQuad::CalcBounds(const FTransform& LocalToWorld) const
{
    return FFXCameraLockedQuad::UnboundedBounds(LocalToWorld);
}

void UFFXSceneTransparentQuad::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!EnsureMaterial())
    {
        SetVisibility(false);
        return;
    }

    UFFXBridgeComponent* BridgeComponent = Bridge.Get(GetWorld());
    const FFXShownScene Scene = BridgeComponent ? BridgeComponent->GetShownScene() : FFXShownScene();
    const bool bHasLayer = Scene.IsValid() && Scene.TransparentColour && Scene.TransparentDepth
                        && Scene.WaterOverBlack && Scene.WaterOverWhite;
    if (!bHasLayer || !BridgeComponent->HasFrameCamera())
    {
        SetVisibility(false);
        return;
    }

    const FVector2f DepthMapping = BridgeComponent->GetFrameCamera().GetDepthMapping();
    if (DepthMapping.X == 0.0f && DepthMapping.Y == 0.0f)
    {
        SetVisibility(false);
        return;
    }

    UFFXSceneMirrorSubsystem* Subsystem = GetWorld()->GetSubsystem<UFFXSceneMirrorSubsystem>();
    FFXDisplayInverse* DisplayInverse = Subsystem ? Subsystem->GetDisplayInverse().Get() : nullptr;
    if (!DisplayInverse || !DisplayInverse->ApplyTo(*LayerMaterial))
    {
        SetVisibility(false);
        return;
    }

    LayerMaterial->SetTextureParameterValue(TEXT("PlateColour"), Scene.Colour);
    LayerMaterial->SetTextureParameterValue(TEXT("PlateDepth"), Scene.Depth);
    LayerMaterial->SetTextureParameterValue(TEXT("LayerColour"), Scene.TransparentColour);
    LayerMaterial->SetTextureParameterValue(TEXT("LayerDepth"), Scene.TransparentDepth);
    LayerMaterial->SetTextureParameterValue(TEXT("WaterOverBlack"), Scene.WaterOverBlack);
    LayerMaterial->SetTextureParameterValue(TEXT("WaterOverWhite"), Scene.WaterOverWhite);
    LayerMaterial->SetScalarParameterValue(TEXT("DepthMappingA"), DepthMapping.X);
    LayerMaterial->SetScalarParameterValue(TEXT("DepthMappingB"), DepthMapping.Y);
    LayerMaterial->SetScalarParameterValue(TEXT("DistanceScale"), FMath::Abs(FFXWorldTransform::PositionScale));

    SetVisibility(true);
    FFXCameraLockedQuad::FaceCamera(*this);
}

bool UFFXSceneTransparentQuad::EnsureMaterial()
{
    if (LayerMaterial) return true;

    UMaterialInterface* Source = LoadObject<UMaterialInterface>(nullptr, LayerMaterialPath);
    if (!Source)
    {
        if (!bWarnedMaterialMissing)
        {
            bWarnedMaterialMissing = true;
            UE_LOG(LogTemp, Warning,
                TEXT("FFXBridge: [transparent-quad] '%s' could not be loaded; FFX's transparent draws will not lie over "
                     "UE5's surfaces. Generate it with ue5-tools/generate_scene_transparent_material.py."),
                LayerMaterialPath);
        }
        return false;
    }

    LayerMaterial = UMaterialInstanceDynamic::Create(Source, this);
    SetMaterial(0, LayerMaterial);
    return LayerMaterial != nullptr;
}
