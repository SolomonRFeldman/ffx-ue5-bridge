#include "ActorReplacement/FFXActorPlacementComponent.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorPlacementComponent)

void UFFXActorPlacementComponent::BeginPlay()
{
    Super::BeginPlay();

    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    FfxActor = Hub ? Hub->GetBoundActor(GetOwner()) : FFFXActorHandle();
    if (!FfxActor.IsSet()) return;

    FrameStartHandle = Hub->OnFrameStart.AddUObject(this, &UFFXActorPlacementComponent::OnFrameStart);
}

void UFFXActorPlacementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>()) Hub->OnFrameStart.Remove(FrameStartHandle);
    Super::EndPlay(EndPlayReason);
}

void UFFXActorPlacementComponent::OnFrameStart(bool bNewUpdate)
{
    if (!bNewUpdate) return;

    const UFFXActorHub& Hub = *GetWorld()->GetSubsystem<UFFXActorHub>();
    FFFXActorPlacementState Placement;
    if (Hub.TryGetPlacement(FfxActor, Placement)) Apply(Hub, Placement);
}

void UFFXActorPlacementComponent::Apply(const UFFXActorHub& Hub, const FFFXActorPlacementState& Placement)
{
    AActor* Owner = GetOwner();
    if (!TryAttach(Hub, Placement))
    {
        Detach();
        Owner->SetActorTransform(Placement.Transform, false, nullptr, ETeleportType::TeleportPhysics);
    }

    if (!LastDrawn.IsSet() || LastDrawn.GetValue() != Placement.bDrawn)
    {
        LastDrawn = Placement.bDrawn;
        Owner->SetActorHiddenInGame(!Placement.bDrawn);
    }
}

bool UFFXActorPlacementComponent::TryAttach(const UFFXActorHub& Hub, const FFFXActorPlacementState& Placement)
{
    if (!Placement.AttachedTo.IsSet()) return false;

    // Bot: FFX's own holder shows, and FFX draws what it holds there.
    const TArray<AActor*> Holders = Hub.GetReplacingActors(Placement.AttachedTo);
    if (Holders.IsEmpty()) return false;

    const EFFXModelPoint Point = Placement.AttachedToPoint;
    FFFXPointSocket Target;
    if (!FFXPointSockets::Find(Holders, Point, Target))
    {
        ReportMissingSocket(*Holders[0], FFXPointSockets::ForPoint(Point));
        return false;
    }

    AActor* Owner = GetOwner();
    USceneComponent* Root = Owner->GetRootComponent();
    if (Root->GetAttachParent() != Target.Parent || Root->GetAttachSocketName() != Target.Socket)
    {
        Owner->AttachToComponent(Target.Parent, FAttachmentTransformRules::KeepWorldTransform, Target.Socket);
    }

    ScaleOnPoint = Placement.Transform.GetScale3D() / Target.Parent->GetSocketTransform(Target.Socket).GetScale3D();
    PlaceOnPoint();
    return true;
}

void UFFXActorPlacementComponent::SetHeldOffset(const FTransform& Offset)
{
    HeldOffset = Offset;
    if (ScaleOnPoint) PlaceOnPoint();
}

void UFFXActorPlacementComponent::PlaceOnPoint()
{
    // Bot: The actor sits so its attach point lands on the point, held off it by HeldOffset, at FFX's scale, in the
    // point's units.
    USceneComponent* Root = GetOwner()->GetRootComponent();
    const USceneComponent* Point = Root->GetAttachParent();
    const FVector PointScale = Point->GetSocketTransform(Root->GetAttachSocketName()).GetScale3D();
    const FTransform Held(HeldOffset.GetRotation(), HeldOffset.GetLocation() / PointScale);

    FTransform Relative = FFXPointSockets::AttachPointOf(*GetOwner(), *ScaleOnPoint).Inverse() * Held;
    Relative.SetScale3D(*ScaleOnPoint);
    Root->SetRelativeTransform(Relative, false, nullptr, ETeleportType::TeleportPhysics);
}

void UFFXActorPlacementComponent::Detach()
{
    ScaleOnPoint.Reset();
    if (GetOwner()->GetRootComponent()->GetAttachParent()) GetOwner()->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
}

void UFFXActorPlacementComponent::ReportMissingSocket(const AActor& Holder, FName Socket)
{
    const FString Missing = Holder.GetName() + Socket.ToString();
    if (Missing == ReportedMissingSocket) return;

    ReportedMissingSocket = Missing;
    UE_LOG(LogTemp, Error, TEXT("[actor-placement] FFX attaches %s to %s, which has no %s point; it stays where FFX puts it"),
           *GetNameSafe(GetOwner()), *Holder.GetName(), *Socket.ToString());
}
