#include "GameState/FFXActor.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "CharacterAnimation/Motion/FFXActorClip.h"
#include "GameState/FFXActorAnimation.h"
#include "GameState/FFXActorLook.h"
#include "GameState/FFXActorPoint.h"
#include "GameState/FFXActorRecords.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXPartySubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActor)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorTypes)

bool UFFXActor::IsPresent() const { return bPresent; }
bool UFFXActor::IsVisible() const { return bPresent && Placement->bDrawn; }
FString UFFXActor::GetModel() const { return FFXModelPath::Describe(ModelId); }
UFFXPartyMember* UFFXActor::GetPartyMember() const { return GetWorld()->GetSubsystem<UFFXPartySubsystem>()->FindMemberWithModel(ModelId); }
FTransform UFFXActor::GetTransform() const { return FFXActorRecords::ToState(*Placement).Transform; }
float UFFXActor::GetSpeed() const { return bPresent ? FFXActorRecords::ToSpeed(Placement->Speed) : 0.0f; }
bool UFFXActor::IsSwimming() const { return bPresent && Placement->bSwims; }
FFFXActorLookRecord UFFXActor::GetLookRecord() const { return FFXActorRecords::ToLook(Placement->Look); }
bool UFFXActor::IsBabbling() const { return bPresent && Clip->Babble.bTalking; }
UFFXActor* UFFXActor::FindHolder() const { return InSlot(Placement->AttachedToSlot); }

UFFXActor* UFFXActor::InSlot(int32 OtherSlot) const
{
    return bPresent ? GetOuterUFFXActorSubsystem()->GetActorInSlot(OtherSlot) : nullptr;
}

FVector UFFXActor::GetModelPoint(EFFXModelPoint Point) const
{
    if (FFFXPointSocket Socket; FFXPointSockets::Find(GetReplacements(), Point, Socket)) return Socket.GetWorldTransform().GetLocation();

    UFFXActorPoses* Poses = GetWorld()->GetSubsystem<UFFXActorPoses>();
    return GetTransform().TransformPosition(Poses->SamplePoint(*this, Point));
}

UFFXActorPoint* UFFXActor::GetLookTarget() const
{
    if (!bPresent || !Placement->Gaze.bLooks) return nullptr;

    // Bot: FFX looks at an actor's head pivot.
    UObject& Outer = *const_cast<UFFXActor*>(this);
    UFFXActor* LookedAt = InSlot(Placement->Gaze.ActorSlot);
    LookTarget = LookedAt ? UFFXActorPoint::OnActor(LookTarget, Outer, *LookedAt, EFFXModelPoint::HeadPivot)
                          : UFFXActorPoint::AtSpot(LookTarget, Outer, FFXActorRecords::ToWorld(Placement->Gaze.At));
    return LookTarget;
}

const FFFXActorClipRecord* UFFXActor::FindClip() const
{
    return Clip->Start.Version != 0 && Clip->Start.ModelId == ModelId ? Clip.Get() : nullptr;
}

UFFXActorLook* UFFXActor::GetLook() const
{
    if (!Look) Look = NewObject<UFFXActorLook>(const_cast<UFFXActor*>(this));
    return Look;
}

UFFXActorAnimation* UFFXActor::GetAnimation() const
{
    if (!FindClip()) return nullptr;

    if (!Animation) Animation = NewObject<UFFXActorAnimation>(const_cast<UFFXActor*>(this));
    return Animation;
}

bool UFFXActor::IsHeldAt(EFFXModelPoint Point) const
{
    return FindHolder() && static_cast<EFFXModelPoint>(Placement->AttachedToPoint) == Point;
}

UFFXActorPoint* UFFXActor::GetHoldPoint() const
{
    UFFXActor* Holder = FindHolder();
    if (!Holder) return nullptr;

    HoldPoint = UFFXActorPoint::OnActor(HoldPoint, *const_cast<UFFXActor*>(this), *Holder, static_cast<EFFXModelPoint>(Placement->AttachedToPoint));
    return HoldPoint;
}

TArray<UFFXActor*> UFFXActor::GetHeldActors() const
{
    if (!bPresent) return {};
    return GetOuterUFFXActorSubsystem()->GetActors().FilterByPredicate([this](const UFFXActor* Actor) { return Actor->Placement->AttachedToSlot == Slot; });
}

bool UFFXActor::TryGetPlacement(FFFXActorPlacementState& State) const
{
    if (!bPresent) return false;

    State = FFXActorRecords::ToState(*Placement);
    State.FrameId = GetOuterUFFXActorSubsystem()->GetFrameId();
    State.AttachedTo = FindHolder();
    return true;
}

bool UFFXActor::IsReplaced() const { return IsReplacedByMod() || !GetReplacements().IsEmpty(); }
bool UFFXActor::IsReplacedByMod() const { return bPresent && GetOuterUFFXActorSubsystem()->IsModelReplaced(ModelId); }
TArray<AActor*> UFFXActor::GetReplacements() const { return bPresent ? GetOuterUFFXActorSubsystem()->FindStandIns(*this, EFFXStandInRole::Replaces) : TArray<AActor*>(); }
TArray<AActor*> UFFXActor::GetAdditions() const { return bPresent ? GetOuterUFFXActorSubsystem()->FindStandIns(*this, EFFXStandInRole::Adds) : TArray<AActor*>(); }
TArray<AActor*> UFFXActor::GetStandIns() const { return bPresent ? GetOuterUFFXActorSubsystem()->FindStandIns(*this, {}) : TArray<AActor*>(); }
