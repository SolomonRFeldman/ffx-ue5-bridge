#include "GameState/FFXActionEffect.h"

#include "GameState/FFXStatusEffect.h"
#include "GameState/FFXTableRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActionEffect)

UFFXActionEffect* UFFXActionEffect::Make(UObject& Keeper, const FFFXActionEffectRecord& Row)
{
    UFFXActionEffect* ActionEffect = NewObject<UFFXActionEffect>(&Keeper);
    ActionEffect->Row = MakePimpl<FFFXActionEffectRecord>(Row);
    ActionEffect->Statuses = UFFXStatusEffect::MakeEach(*ActionEffect, Row.Statuses);
    return ActionEffect;
}

int32 UFFXActionEffect::GetPower() const { return Row->Power; }
int32 UFFXActionEffect::GetHitCount() const { return Row->HitCount; }
TArray<EFFXElement> UFFXActionEffect::GetElements() const { return Row->Elements; }
bool UFFXActionEffect::IsPhysical() const { return Row->bPhysical; }
bool UFFXActionEffect::IsMagical() const { return Row->bMagical; }
bool UFFXActionEffect::Heals() const { return Row->bHeals; }
bool UFFXActionEffect::RemovesStatuses() const { return Row->bRemovesStatuses; }
TArray<UFFXStatusEffect*> UFFXActionEffect::GetStatuses() const { return ObjectPtrDecay(Statuses); }
