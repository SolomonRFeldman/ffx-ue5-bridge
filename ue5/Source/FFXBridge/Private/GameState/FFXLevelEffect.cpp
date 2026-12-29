#include "GameState/FFXLevelEffect.h"

#include "GameState/FFXActor.h"
#include "GameState/FFXLevelRecords.h"
#include "GameState/FFXLevelSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXLevelEffect)

bool UFFXLevelEffect::IsPresent() const { return bPresent; }
const FString& UFFXLevelEffect::GetLevelName() const { return LevelName; }
int32 UFFXLevelEffect::GetEntry() const { return Entry; }
EFFXLevelEffectRunState UFFXLevelEffect::GetRunState() const { return bPresent ? Record->RunState : EFFXLevelEffectRunState::Stopped; }

bool UFFXLevelEffect::TryGetTransform(FTransform& Transform) const
{
    if (!Record->bHasWorldMatrix) return false;

    Transform = FFXLevelRecords::ToEffectTransform(Record->WorldMatrix);
    return true;
}

UFFXActor* UFFXLevelEffect::GetBoundActor() const
{
    return bPresent ? GetOuterUFFXLevelSubsystem()->GetActorInSlot(Record->BoundToSlot) : nullptr;
}

bool UFFXLevelEffect::TryGetBoundBone(int32& Bone) const
{
    if (!GetBoundActor()) return false;

    Bone = Record->BoundBone;
    return true;
}

bool UFFXLevelEffect::IsReplaced() const { return bPresent && GetOuterUFFXLevelSubsystem()->IsEffectReplaced(*this); }
TArray<AActor*> UFFXLevelEffect::GetReplacements() const { return bPresent ? GetOuterUFFXLevelSubsystem()->FindEffectStandIns(*this, EFFXStandInRole::Replaces) : TArray<AActor*>(); }
TArray<AActor*> UFFXLevelEffect::GetAdditions() const { return bPresent ? GetOuterUFFXLevelSubsystem()->FindEffectStandIns(*this, EFFXStandInRole::Adds) : TArray<AActor*>(); }
TArray<AActor*> UFFXLevelEffect::GetStandIns() const { return bPresent ? GetOuterUFFXLevelSubsystem()->FindEffectStandIns(*this, {}) : TArray<AActor*>(); }
