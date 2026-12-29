#include "ActorReplacement/FFXActorPlacementComponent.h"

#include "ActorReplacement/FFXActorStandInSpawner.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorPlacementComponent)

void UFFXActorPlacementComponent::BeginPlay()
{
    Super::BeginPlay();

    const UFFXActorSubsystem* Actors = GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    FfxActor = Actors ? Actors->GetActorOf(GetOwner()) : nullptr;
    if (!FfxActor) return;

    StandInsReadyHandle = GetWorld()->GetSubsystem<UFFXActorStandInSpawner>()->OnStandInsReady.AddUObject(this, &UFFXActorPlacementComponent::Place);
}

void UFFXActorPlacementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UFFXActorStandInSpawner* Spawner = GetWorld()->GetSubsystem<UFFXActorStandInSpawner>()) Spawner->OnStandInsReady.Remove(StandInsReadyHandle);
    Super::EndPlay(EndPlayReason);
}

void UFFXActorPlacementComponent::Place()
{
    // Bot: One that only stays until its effects end no longer follows the actor, as another may stand in for it.
    if (GetWorld()->GetSubsystem<UFFXActorSubsystem>()->GetActorOf(GetOwner()) != FfxActor) return;

    FFFXActorPlacementState Placement;
    if (FfxActor->TryGetPlacement(Placement)) Apply(Placement);
}

void UFFXActorPlacementComponent::Apply(const FFFXActorPlacementState& Placement)
{
    AActor* Owner = GetOwner();
    if (!TryAttach(Placement))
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

bool UFFXActorPlacementComponent::TryAttach(const FFFXActorPlacementState& Placement)
{
    if (!Placement.AttachedTo) return false;

    // Bot: FFX's own holder shows, and FFX draws what it holds there.
    const TArray<AActor*> Holders = Placement.AttachedTo->GetReplacements();
    if (Holders.IsEmpty()) return false;

    const EFFXModelPoint Point = Placement.AttachedToPoint;
    FFFXPointSocket Target;
    if (!FFXPointSockets::Find(Holders, Point, Target))
    {
        // Bot: FFX's own model lit by UE5 has its points only once its mesh is in, and FFX draws it until then.
        if (Placement.AttachedTo->IsReplacedByMod()) ReportMissingSocket(*Holders[0], FFXPointSockets::ForPoint(Point));
        return false;
    }

    AActor* Owner = GetOwner();
    USceneComponent* Root = Owner->GetRootComponent();
    if (Root->GetAttachParent() != Target.Parent || Root->GetAttachSocketName() != Target.Socket)
    {
        Owner->AttachToComponent(Target.Parent, FAttachmentTransformRules::KeepWorldTransform, Target.Socket);
    }

    // Bot: The actor's origin sits on the point, as FFX's model origin does, at FFX's scale in the point's units.
    const FVector ScaleOnPoint = Placement.Transform.GetScale3D() / Target.Parent->GetSocketTransform(Target.Socket).GetScale3D();
    Root->SetRelativeTransform(FTransform(FQuat::Identity, FVector::ZeroVector, ScaleOnPoint), false, nullptr, ETeleportType::TeleportPhysics);
    return true;
}

void UFFXActorPlacementComponent::Detach()
{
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
