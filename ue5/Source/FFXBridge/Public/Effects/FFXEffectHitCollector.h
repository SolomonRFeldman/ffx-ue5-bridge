#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleCharacterLayout.h"
#include "Effects/FFXEffectContext.h"

// Bot: Every hit one effect family's live effects applied, by the key its channel names them by. A channel holds only
// an effect's newest hits, so each tick adds the ones not collected yet, in order.
template <typename KeyType>
class TFFXEffectHitCollector
{
public:
    // Bot: Adds the effect's new records as hits; returns how many it had before, so the rest are this tick's.
    // Describe names the effect when the channel dropped hits it applied in one tick.
    int32 Collect(const KeyType& Key, uint32 HitCount, const FFFXEffectHitRecords& Records,
                  TFunctionRef<FFFXEffectHit(const FFFXEffectHitRecord&)> ToHit, TFunctionRef<FString()> Describe)
    {
        FCollected& Collected = ByKey.FindOrAdd(Key);
        const int32 Before = Collected.Hits.Num();
        if (!Records.IsEmpty() && Records[0].Number > Collected.Count)
        {
            UE_LOG(LogTemp, Warning, TEXT("[effects] %s applied %u hits in one tick, more than the channel holds; its stand-in misses hits %u-%u."),
                   *Describe(), HitCount - Collected.Count, Collected.Count, Records[0].Number - 1);
        }
        for (const FFFXEffectHitRecord& Record : Records)
        {
            if (Record.Number >= Collected.Count) Collected.Hits.Add(ToHit(Record));
        }
        Collected.Count = HitCount;
        return Before;
    }

    const TArray<FFFXEffectHit>& Hits(const KeyType& Key) const
    {
        static const TArray<FFFXEffectHit> None;
        const FCollected* Collected = ByKey.Find(Key);
        return Collected ? Collected->Hits : None;
    }

    void KeepOnly(const TSet<KeyType>& Present)
    {
        for (auto It = ByKey.CreateIterator(); It; ++It)
        {
            if (!Present.Contains(It->Key)) It.RemoveCurrent();
        }
    }

private:
    struct FCollected
    {
        uint32 Count = 0;
        TArray<FFFXEffectHit> Hits;
    };

    TMap<KeyType, FCollected> ByKey;
};
