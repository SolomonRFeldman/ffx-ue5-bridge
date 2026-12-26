#include "SceneCapture/FFXSceneMirrorQuad.h"

#include "Effects/FFXEffectStreamSubsystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Engine/StaticMesh.h"
#include "FFXBridgeComponent.h"
#include "FFXMirrorTexture.h"
#include "Lighting/FFXRoomLights.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SceneCapture/FFXCameraLockedQuad.h"
#include "SceneCapture/FFXDisplayInverse.h"
#include "SceneCapture/FFXSceneTransparentQuad.h"
#include "SceneViewExtension.h"
#include "StaticMeshSceneProxy.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const TCHAR* MirrorMaterialPath   = TEXT("/Game/Materials/M_FFXSceneOpaque.M_FFXSceneOpaque");
    const TCHAR* MirrorQuadMeshPath         = TEXT("/Engine/BasicShapes/Plane.Plane");

    // Bot: Draws only while FFX's frame has a mirrored scene, which the render thread learns as the frame arrives, and
    // leaves the quad out of velocity calculations for things like AA.
    class FFFXSceneMirrorQuadProxy final : public FStaticMeshSceneProxy
    {
    public:
        FFFXSceneMirrorQuadProxy(UStaticMeshComponent* Component, TSharedRef<const FFXShownScene> InScene)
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
            Relevance.bVelocityRelevance = false;
            Relevance.bDrawRelevance &= Scene->ShowsOpaque();
            return Relevance;
        }

    private:
        TSharedRef<const FFXShownScene> Scene;
    };
}

UFFXSceneMirrorQuad::UFFXSceneMirrorQuad()
{
    PrimaryComponentTick.bCanEverTick = true;
    // Bot: The photo mode moves the camera then.
    PrimaryComponentTick.bTickEvenWhenPaused = true;

    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(MirrorQuadMeshPath);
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
    const UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>();
    return Effects ? ::new FFFXSceneMirrorQuadProxy(this, Effects->GetShownScene()) : nullptr;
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

void UFFXSceneMirrorQuad::Hide()
{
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
    const UFFXEffectStreamSubsystem* Effects = GetWorld()->GetSubsystem<UFFXEffectStreamSubsystem>();
    if (!BridgeComponent || !BridgeComponent->HasFrameCamera() || !Effects)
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

    MirrorMaterial->SetTextureParameterValue(TEXT("MirrorColour"), Effects->GetSceneTexture(EFFXSceneTexture::Colour));
    MirrorMaterial->SetTextureParameterValue(TEXT("MirrorDepth"), Effects->GetSceneTexture(EFFXSceneTexture::Depth));

    constexpr float DistanceScale = FFXWorldTransform::PositionScale < 0.0f
                                  ? -FFXWorldTransform::PositionScale
                                  :  FFXWorldTransform::PositionScale;

    MirrorMaterial->SetScalarParameterValue(TEXT("DepthMappingA"), DepthMapping.X);
    MirrorMaterial->SetScalarParameterValue(TEXT("DepthMappingB"), DepthMapping.Y);
    MirrorMaterial->SetScalarParameterValue(TEXT("DistanceScale"), DistanceScale);
    MirrorMaterial->SetScalarParameterValue(TEXT("ColourScale"), Brightness);
    MirrorMaterial->SetScalarParameterValue(TEXT("ShowsClearColour"), Subsystem->ShowsClearColour() ? 1.0f : 0.0f);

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

    if (!DisplayInverse.IsValid())
    {
        DisplayInverse = FSceneViewExtensions::NewExtension<FFXDisplayInverse>(&InWorld);
    }
}

bool UFFXSceneMirrorSubsystem::ShowsClearColour() const
{
    return static_cast<bool>(TActorIterator<AFFXRoomLights>(GetWorld()));
}

void UFFXSceneMirrorSubsystem::Deinitialize()
{
    DisplayInverse.Reset();

    Super::Deinitialize();
}
