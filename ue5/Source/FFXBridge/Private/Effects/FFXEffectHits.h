#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectContext.h"
#include "GameState/FFXBattleRecords.h"

// Bot: The hits of one family's live effects as their stand-ins are told of them, by the key the family names an effect by: each with
// its target as it was when the hit came.
template <typename KeyType>
class TFFXEffectHits
{
public:
    // Bot: Applied is every hit of the effect so far. NowSeen gives one that is new since the last time.
    const TArray<FFFXEffectHit>& Follow(const KeyType& Key, const TArray<FFFXHitRecord>& Applied, TFunctionRef<FFFXEffectHit(const FFFXHitRecord&)> NowSeen)
    {
        TArray<FFFXEffectHit>& Seen = SeenByKey.FindOrAdd(Key);
        while (Seen.Num() < Applied.Num())
        {
            FFFXEffectHit Hit = NowSeen(Applied[Seen.Num()]);
            Hit.Number = Seen.Num();
            Seen.Add(MoveTemp(Hit));
        }
        return Seen;
    }

    void KeepOnly(const TSet<KeyType>& Present)
    {
        for (auto It = SeenByKey.CreateIterator(); It; ++It)
        {
            if (!Present.Contains(It->Key)) It.RemoveCurrent();
        }
    }

private:
    TMap<KeyType, TArray<FFFXEffectHit>> SeenByKey;
};
