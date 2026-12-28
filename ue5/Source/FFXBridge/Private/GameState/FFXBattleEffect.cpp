#include "GameState/FFXBattleEffect.h"

#include "Effects/FFXBattleEffectKey.h"
#include "Effects/FFXEffectRegistry.h"
#include "Engine/World.h"
#include "GameState/FFXBattleRecords.h"
#include "GameState/FFXBattleSubsystem.h"
#include "GameState/FFXCombatant.h"
#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleEffect)

const FFFXBattleEffectRecord& UFFXBattleEffect::GetRecord() const
{
    CastChecked<UFFXBattleSubsystem>(GetOuter())->Refresh();
    return *Record;
}

bool UFFXBattleEffect::IsPresent() const
{
    GetRecord();
    return bPresent;
}

UFFXCombatant* UFFXBattleEffect::GetDrawnOn() const
{
    GetRecord();
    return DrawnOn;
}

UFFXCombatant* UFFXBattleEffect::GetAttacker() const
{
    GetRecord();
    return Attacker;
}

TArray<UFFXCombatant*> UFFXBattleEffect::GetTargets() const
{
    GetRecord();
    return ObjectPtrDecay(Targets);
}

const TArray<FFFXHit>& UFFXBattleEffect::GetHits() const
{
    GetRecord();
    return Hits;
}

bool UFFXBattleEffect::GetTrail(FVector& Start, FVector& End, FLinearColor& Colour) const
{
    const FFFXBattleEffectRecord& Now = GetRecord();
    if (!Now.bHasTrail) return false;

    // Bot: FFX's 0x80 is 1.0.
    const auto Channel = [&Now](int32 Byte) { return (Now.TrailColour >> Byte * 8 & 0xFF) / 128.f; };
    Start = FFXWorldTransform::PointMatrix().TransformPosition(Now.TrailStart);
    End = FFXWorldTransform::PointMatrix().TransformPosition(Now.TrailEnd);
    Colour = FLinearColor(Channel(0), Channel(1), Channel(2), Channel(3));
    return true;
}

TArray<AActor*> UFFXBattleEffect::GetStandIns(bool bAdded) const
{
    if (!IsPresent()) return {};

    const UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    for (const FFFXEffectHandle& Playing : Registry.GetBattleEffects(GetSource(), Record->EffNo))
    {
        if (Registry.GetState(Playing)->Context.Instance == Record->Instance) return Registry.GetStandIns(Playing, bAdded ? EFFXStandInRole::Adds : EFFXStandInRole::Replaces);
    }
    return {};
}

int32 UFFXBattleEffect::GetInstance() const { return GetRecord().Instance; }
FString UFFXBattleEffect::GetSource() const { return FFXBattleEffectKey::DescribeSource(static_cast<uint16>(GetRecord().Source)); }
EFFXBattleEffectRole UFFXBattleEffect::GetRole() const { return GetRecord().Role; }
int32 UFFXBattleEffect::GetEffNo() const { return GetRecord().EffNo; }
int32 UFFXBattleEffect::GetCopy() const { return GetRecord().Copy; }
int32 UFFXBattleEffect::GetCopyCount() const { return GetRecord().CopyCount; }
