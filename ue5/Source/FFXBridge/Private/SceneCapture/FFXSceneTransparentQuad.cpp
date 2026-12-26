#include "SceneCapture/FFXSceneTransparentQuad.h"

#include "Effects/FFXEffectStreamSubsystem.h"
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
#include "StaticMeshSceneProxy.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const TCHAR* LayerMaterialPath = TEXT("/Game/Materials/M_FFXSceneTransparent.M_FFXSceneTransparent");
    const TCHAR* TransparentQuadMeshPath      = TEXT("/Engine/BasicShapes/Plane.Plane");

    // Bot: UE5 sorts translucency per primitive, back to front, lowest priority first.
    constexpr int32 BehindUE5Translucency = -32768;

    // Bot: Draws only while FFX's frame has transparent draws, which the render thread learns as the frame arrives.
    class FFFXSceneTransparentQuadProxy final : public FStaticMeshSceneProxy
    {
    public:
        FFFXSceneTransparentQuadProxy(UStaticMeshComponent* Component, TSharedRef<const FFXShownScene> InScene)
            : FStaticMeshSceneProxy(Component, false)
            , Scene(InScene)
        {
        }

        virtual SIZE_T GetTypeHash() const override
        {
            static SIZE_T UniquePointer;
            return reinterpret_cast<SIZE_T>(&UniquePointer);
        }

        virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
        {
            FPrimitiveViewRelevance Relevance = FStaticMeshSceneProxy::GetViewRelevance(View);
            Relevance.bDrawRelevance &= Scene->ShowsTransparent();
            return Relevance;
        }

    private:
        TSharedRef<const FFXShownScene> Scene;
    };
}

UFFXSceneTransparentQuad::UFFXSceneTransparentQuad()
{
    PrimaryComponentTick.bCanEverTick = true;
    // Bot: The photo mode moves the camera then.
    PrimaryComponentTick.bTickEvenWhenPaused = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TransparentQuadMeshPath);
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

FPrimitiveSceneProxy* UFFXSceneTransparentQuad::CreateStaticMeshSceneProxy(
    Nanite::FMaterialAudit& NaniteMaterials, bool bCreateNanite)
{
    const UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>();
    return Effects ? ::new FFFXSceneTransparentQuadProxy(this, Effects->GetShownScene()) : nullptr;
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
    const UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>();
    if (!BridgeComponent || !BridgeComponent->HasFrameCamera() || !Effects)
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

    LayerMaterial->SetTextureParameterValue(TEXT("PlateColour"), Effects->GetSceneTexture(EFFXSceneTexture::Colour));
    LayerMaterial->SetTextureParameterValue(TEXT("PlateDepth"), Effects->GetSceneTexture(EFFXSceneTexture::Depth));
    LayerMaterial->SetTextureParameterValue(TEXT("LayerColour"), Effects->GetSceneTexture(EFFXSceneTexture::TransparentColour));
    LayerMaterial->SetTextureParameterValue(TEXT("LayerDepth"), Effects->GetSceneTexture(EFFXSceneTexture::TransparentDepth));
    LayerMaterial->SetTextureParameterValue(TEXT("WaterOverBlack"), Effects->GetSceneTexture(EFFXSceneTexture::WaterOverBlack));
    LayerMaterial->SetTextureParameterValue(TEXT("WaterOverWhite"), Effects->GetSceneTexture(EFFXSceneTexture::WaterOverWhite));
    LayerMaterial->SetScalarParameterValue(TEXT("DepthMappingA"), DepthMapping.X);
    LayerMaterial->SetScalarParameterValue(TEXT("DepthMappingB"), DepthMapping.Y);
    LayerMaterial->SetScalarParameterValue(TEXT("DistanceScale"), FMath::Abs(FFXWorldTransform::PositionScale));
    LayerMaterial->SetScalarParameterValue(TEXT("ShowsClearColour"), Subsystem->ShowsClearColour() ? 1.0f : 0.0f);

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
