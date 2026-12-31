#include "GameState/FFXStats.h"

#include "GameState/FFXStatsRecord.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXStats)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXStatsRecord)

UFFXStats* UFFXStats::Make(UObject& Whose, TFunction<const FFFXStatsRecord&()> Read)
{
    UFFXStats* Stats = NewObject<UFFXStats>(&Whose);
    Stats->Read = MoveTemp(Read);
    return Stats;
}

int32 UFFXStats::GetStrength() const { return Read().Strength; }
int32 UFFXStats::GetDefense() const { return Read().Defense; }
int32 UFFXStats::GetMagic() const { return Read().Magic; }
int32 UFFXStats::GetMagicDefense() const { return Read().MagicDefense; }
int32 UFFXStats::GetAgility() const { return Read().Agility; }
int32 UFFXStats::GetLuck() const { return Read().Luck; }
int32 UFFXStats::GetEvasion() const { return Read().Evasion; }
int32 UFFXStats::GetAccuracy() const { return Read().Accuracy; }
