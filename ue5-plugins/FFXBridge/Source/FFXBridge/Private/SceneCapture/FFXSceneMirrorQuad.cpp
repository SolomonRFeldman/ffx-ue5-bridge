#include "SceneCapture/FFXSceneMirrorQuad.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Engine/StaticMesh.h"
#include "FFXBridgeComponent.h"
#include "FFXMirrorTexture.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "SceneCapture/FFXExposureMask.h"
#include "SceneCapture/FFXMirrorRing.h"
#include "SceneViewExtension.h"
#include "StaticMeshSceneProxy.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "SceneCapture/FFXStreamCamera.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"

namespace
{
    const TCHAR* ColourSharedNameBase = TEXT("FFX_GPU_SceneMirrorColour");
    const TCHAR* DepthSharedNameBase  = TEXT("FFX_GPU_SceneMirrorDepth");
    const TCHAR* MirrorMaterialPath   = TEXT("/Game/Materials/M_FFXSceneMirror.M_FFXSceneMirror");
    const TCHAR* QuadMeshPath         = TEXT("/Engine/BasicShapes/Plane.Plane");

    // Bot: The engine plane is 100x100 units, so a unit of scale is 100cm of quad.
    constexpr float PlaneMeshExtent = 100.0f;

    constexpr float FrustumSlack = 2.0f;

    constexpr float UnboundedExtent = 1.0e7f;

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
    const FVector Origin = LocalToWorld.GetLocation();
    return FBoxSphereBounds(Origin, FVector(UnboundedExtent), UnboundedExtent);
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
                TEXT("FFXBridge: [mirror-quad] '%s' could not be loaded; the layer will not draw."),
                MirrorMaterialPath);
        }
        return false;
    }

    MirrorMaterial = UMaterialInstanceDynamic::Create(Source, this);
    SetMaterial(0, MirrorMaterial);
    return MirrorMaterial != nullptr;
}

bool UFFXSceneMirrorQuad::EnsureTextures()
{
    if (ColourTextures.Num() == FFXMirrorRing::SlotCount && DepthTextures.Num() == FFXMirrorRing::SlotCount)
    {
        return true;
    }

    TArray<TObjectPtr<UFFXMirrorTexture>> Colour;
    TArray<TObjectPtr<UFFXMirrorTexture>> Depth;
    for (int32 Slot = 0; Slot < FFXMirrorRing::SlotCount; ++Slot)
    {
        UFFXMirrorTexture* SlotColour = FFXSceneTextureLibrary::OpenSharedTextureByName(
            FString::Printf(TEXT("%s%d"), ColourSharedNameBase, Slot), this);
        UFFXMirrorTexture* SlotDepth = FFXSceneTextureLibrary::OpenSharedTextureByName(
            FString::Printf(TEXT("%s%d"), DepthSharedNameBase, Slot), this);
        if (!SlotColour || !SlotDepth)
        {
            return false;
        }
        Colour.Add(SlotColour);
        Depth.Add(SlotDepth);
    }

    ColourTextures = MoveTemp(Colour);
    DepthTextures  = MoveTemp(Depth);

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: [mirror-quad] %d shared ring slots bound"), FFXMirrorRing::SlotCount);
    return true;
}

FFXExposureMask* UFFXSceneMirrorQuad::ResolveExposureMask() const
{
    UFFXSceneMirrorSubsystem* Subsystem =
        GetWorld() ? GetWorld()->GetSubsystem<UFFXSceneMirrorSubsystem>() : nullptr;

    return Subsystem ? Subsystem->GetExposureMask().Get() : nullptr;
}

UFFXBridgeComponent* UFFXSceneMirrorQuad::ResolveBridge()
{
    if (UFFXBridgeComponent* Cached = Bridge.Get())
    {
        return Cached;
    }

    for (TObjectIterator<UFFXBridgeComponent> It; It; ++It)
    {
        if (It->GetWorld() == GetWorld())
        {
            Bridge = *It;
            return *It;
        }
    }
    return nullptr;
}

void UFFXSceneMirrorQuad::FaceCamera()
{
    APlayerCameraManager* CameraManager = UGameplayStatics::GetPlayerCameraManager(this, 0);
    if (!CameraManager) return;

    const FVector  CameraLocation = CameraManager->GetCameraLocation();
    const FRotator CameraRotation = CameraManager->GetCameraRotation();
    const float    HorizontalFov  = CameraManager->GetFOVAngle();

    const float Distance   = GNearClippingPlane * 1.05f;
    const float HalfExtent = Distance * FMath::Tan(FMath::DegreesToRadians(HorizontalFov * 0.5f)) * FrustumSlack;

    const FVector Forward = CameraRotation.Vector();

    SetWorldLocationAndRotation(
        CameraLocation + Forward * Distance,
        FRotationMatrix::MakeFromZ(-Forward).Rotator());

    const float Scale = (HalfExtent * 2.0f) / PlaneMeshExtent;
    SetWorldScale3D(FVector(Scale, Scale, 1.0f));
}

void UFFXSceneMirrorQuad::TickComponent(
    float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!EnsureMaterial()) return;

    UFFXBridgeComponent* BridgeComponent = ResolveBridge();
    if (!BridgeComponent || !BridgeComponent->HasFrameCamera() || !EnsureTextures())
    {
        if (FFXExposureMask* Mask = ResolveExposureMask()) Mask->ClearMirror();
        SetVisibility(false);
        return;
    }

    const FFXStreamCamera& Camera = BridgeComponent->GetFrameCamera();
    const FVector2f DepthMapping = Camera.GetDepthMapping();
    if (DepthMapping.X == 0.0f && DepthMapping.Y == 0.0f)
    {
        if (FFXExposureMask* Mask = ResolveExposureMask()) Mask->ClearMirror();
        SetVisibility(false);
        return;
    }

    const int32 Slot = FFXMirrorRing::SlotOf(BridgeComponent->GetFrameId());
    MirrorMaterial->SetTextureParameterValue(TEXT("MirrorColour"), ColourTextures[Slot]);
    MirrorMaterial->SetTextureParameterValue(TEXT("MirrorDepth"), DepthTextures[Slot]);

    constexpr float DistanceScale = FFXWorldTransform::PositionScale < 0.0f
                                  ? -FFXWorldTransform::PositionScale
                                  :  FFXWorldTransform::PositionScale;

    MirrorMaterial->SetScalarParameterValue(TEXT("DepthMappingA"), DepthMapping.X);
    MirrorMaterial->SetScalarParameterValue(TEXT("DepthMappingB"), DepthMapping.Y);
    MirrorMaterial->SetScalarParameterValue(TEXT("DistanceScale"), DistanceScale);
    MirrorMaterial->SetScalarParameterValue(TEXT("ColourScale"), Brightness);

    if (FFXExposureMask* Mask = ResolveExposureMask())
    {
        Mask->SetMirror(DepthTextures[Slot], DepthMapping, DistanceScale);
    }

    SetVisibility(true);
    FaceCamera();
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

    if (!ExposureMask.IsValid())
    {
        ExposureMask = FSceneViewExtensions::NewExtension<FFXExposureMask>();
    }
}

void UFFXSceneMirrorSubsystem::Deinitialize()
{
    ExposureMask.Reset();

    Super::Deinitialize();
}
