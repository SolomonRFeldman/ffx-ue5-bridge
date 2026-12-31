#include "GameState/FFXStatusEffect.h"

#include "GameState/FFXTableRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXStatusEffect)

TArray<TObjectPtr<UFFXStatusEffect>> UFFXStatusEffect::MakeEach(UObject& Whose, const TArray<FFFXStatusEffectRecord>& Rows)
{
    TArray<TObjectPtr<UFFXStatusEffect>> Effects;
    for (const FFFXStatusEffectRecord& Row : Rows)
    {
        UFFXStatusEffect* Effect = Effects.Add_GetRef(NewObject<UFFXStatusEffect>(&Whose));
        Effect->Status = Row.Status;
        Effect->Chance = Row.Chance;
        Effect->Turns = Row.Turns;
    }
    return Effects;
}

EFFXStatus UFFXStatusEffect::GetStatus() const { return Status; }
int32 UFFXStatusEffect::GetChance() const { return Chance; }
int32 UFFXStatusEffect::GetTurns() const { return Turns; }
