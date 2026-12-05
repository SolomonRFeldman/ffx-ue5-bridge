#include "SceneCapture/FFXSceneMirrorQuad.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Engine/StaticMesh.h"
#include "FFXBridgeComponent.h"
#include "FFXMirrorTexture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SceneCapture/FFXCameraLockedQuad.h"
#include "SceneCapture/FFXDisplayInverse.h"
#include "SceneCapture/FFXExposureMask.h"
#include "SceneCapture/FFXSceneTransparentQuad.h"
#include "SceneViewExtension.h"
#include "StaticMeshSceneProxy.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const TCHAR* MirrorMaterialPath   = TEXT("/Game/Materials/M_FFXSceneOpaque.M_FFXSceneOpaque");
    const TCHAR* QuadMeshPath         = TEXT("/Engine/BasicShapes/Plane.Plane");

    // Removes the quad from velocity calculations for things like AA.
    class FFFXSceneMirrorQuadProxy final : public FStaticMeshSceneProxy
    {
    public:
        explicit FFFXSceneMirrorQuadProxy(UStaticMeshComponent* Component)
            : FStaticMeshSceneProxy(Component, false)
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
            Relevance.bVelocityRelevance = false;
            return Relevance;
        }
    };
}

UFFXSceneMirrorQuad::UFFXSceneMirrorQuad()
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
    bAffectDynamicIndirectLighting = false;
    bAffectDistanceFieldLighting   = false;
    bVisibleInRayTracing           = false;
}

FBoxSphereBounds UFFXSceneMirrorQuad::CalcBounds(const FTransform& LocalToWorld) const
{
    return FFXCameraLockedQuad::UnboundedBounds(LocalToWorld);
}

FPrimitiveSceneProxy* UFFXSceneMirrorQuad::CreateStaticMeshSceneProxy(
    Nanite::FMaterialAudit& NaniteMaterials, bool bCreateNanite)
{
    return ::new FFFXSceneMirrorQuadProxy(this);
}

bool UFFXSceneMirrorQuad::EnsureMaterial()
{
    if (MirrorMaterial)
    {
        return true;
    }

    UMaterialInterface* Source = LoadObject<UMaterialInterface>(nullptr, MirrorMaterialPath);
    if (!Source)
    {
        if (!bWarnedMaterialMissing)
        {
            bWarnedMaterialMissing = true;
            UE_LOG(LogTemp, Warning,
                TEXT("FFXBridge: [mirror-quad] '%s' could not be loaded; the layer will not draw. Generate it with "
                     "ue5-tools/generate_scene_opaque_material.py."),
                MirrorMaterialPath);
        }
        return false;
    }

    MirrorMaterial = UMaterialInstanceDynamic::Create(Source, this);
    SetMaterial(0, MirrorMaterial);
    return MirrorMaterial != nullptr;
}

FFXExposureMask* UFFXSceneMirrorQuad::ResolveExposureMask() const
{
    UFFXSceneMirrorSubsystem* Subsystem =
        GetWorld() ? GetWorld()->GetSubsystem<UFFXSceneMirrorSubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetExposureMask().Get() : nullptr;
}

void UFFXSceneMirrorQuad::Hide()
{
    if (FFXExposureMask* Mask = ResolveExposureMask()) Mask->ClearMirror();
    SetVisibility(false);
}

void UFFXSceneMirrorQuad::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!EnsureMaterial())
    {
        Hide();
        return;
    }

    UFFXBridgeComponent* BridgeComponent = Bridge.Get(GetWorld());
    const FFXShownScene Scene = BridgeComponent ? BridgeComponent->GetShownScene() : FFXShownScene();
    if (!BridgeComponent || !BridgeComponent->HasFrameCamera() || !Scene.IsValid())
    {
        Hide();
        return;
    }

    const FFXStreamCamera& Camera = BridgeComponent->GetFrameCamera();
    const FVector2f DepthMapping = Camera.GetDepthMapping();
    if (DepthMapping.X == 0.0f && DepthMapping.Y == 0.0f)
    {
        Hide();
        return;
    }

    UFFXSceneMirrorSubsystem* Subsystem = GetWorld()->GetSubsystem<UFFXSceneMirrorSubsystem>();
    FFXDisplayInverse* DisplayInverse = Subsystem ? Subsystem->GetDisplayInverse().Get() : nullptr;
    if (!DisplayInverse || !DisplayInverse->ApplyTo(*MirrorMaterial))
    {
        Hide();
        return;
    }

    MirrorMaterial->SetTextureParameterValue(TEXT("MirrorColour"), Scene.Colour);
    MirrorMaterial->SetTextureParameterValue(TEXT("MirrorDepth"), Scene.Depth);

    constexpr float DistanceScale = FFXWorldTransform::PositionScale < 0.0f
                                  ? -FFXWorldTransform::PositionScale
                                  :  FFXWorldTransform::PositionScale;

    MirrorMaterial->SetScalarParameterValue(TEXT("DepthMappingA"), DepthMapping.X);
    MirrorMaterial->SetScalarParameterValue(TEXT("DepthMappingB"), DepthMapping.Y);
    MirrorMaterial->SetScalarParameterValue(TEXT("DistanceScale"), DistanceScale);
    MirrorMaterial->SetScalarParameterValue(TEXT("ColourScale"), Brightness);

    if (FFXExposureMask* Mask = ResolveExposureMask())
    {
        Mask->SetMirror(Scene.Depth, Scene.TransparentDepth, DepthMapping, DistanceScale);
    }

    SetVisibility(true);
    FFXCameraLockedQuad::FaceCamera(*this);
}

void UFFXSceneMirrorSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    FActorSpawnParameters SpawnParameters;
    SpawnParameters.Name         = TEXT("FFXSceneMirrorQuad");
    SpawnParameters.ObjectFlags |= RF_Transient;
    SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    QuadActor = InWorld.SpawnActor<AActor>(AActor::StaticClass(), SpawnParameters);
    if (!QuadActor)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: [mirror-quad] could not spawn its actor"));
        return;
    }

    UFFXSceneMirrorQuad* Quad = NewObject<UFFXSceneMirrorQuad>(QuadActor);
    QuadActor->SetRootComponent(Quad);
    Quad->RegisterComponent();

    UFFXSceneTransparentQuad* TransparentQuad = NewObject<UFFXSceneTransparentQuad>(QuadActor);
    TransparentQuad->SetupAttachment(Quad);
    TransparentQuad->RegisterComponent();

    if (!ExposureMask.IsValid())
    {
        ExposureMask = FSceneViewExtensions::NewExtension<FFXExposureMask>();
    }

    if (!DisplayInverse.IsValid())
    {
        DisplayInverse = FSceneViewExtensions::NewExtension<FFXDisplayInverse>(&InWorld);
    }
}

void UFFXSceneMirrorSubsystem::Deinitialize()
{
    ExposureMask.Reset();
    DisplayInverse.Reset();

    Super::Deinitialize();
}
