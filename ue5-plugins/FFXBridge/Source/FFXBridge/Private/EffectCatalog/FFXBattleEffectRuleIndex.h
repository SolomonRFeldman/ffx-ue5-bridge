#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "GameFramework/Actor.h"
#include "NiagaraSystem.h"

// Bot: The ReplacementMap's battle effect rules with the FFXBattleEffectKey rule keys each lists, re-read when the map
// is republished, and the edits the FFX Effects tab makes to them (FFXBattleEffectRuleEdits). A row's keys all belong
// to one every-model row.
class FFFXBattleEffectRuleIndex
{
public:
    struct FRule
    {
        FString Name;
        TSoftObjectPtr<UNiagaraSystem> Niagara;
        TSoftClassPtr<AActor> ReplacedBy;
        bool bEnabled = true;
        TSet<int32> Keys;
    };

    void Update();
    uint32 GetRevision() const { return Revision.Get(0); }

    // Bot: The rules listing any of Keys, enabled or not, in map order.
    TArray<const FRule*> Listing(TConstArrayView<int32> Keys) const;

    int32 NumKeys() const { return RuleIndicesByKey.Num(); }

    // Bot: What rules do, e.g. "NS_FFXBladeTrail", "Hide only", "NS_FFXBladeTrail + BP_Sparks".
    static FString Describe(const TArray<FRule>& Rules);

    void SetStandIn(const TArray<int32>& Keys, const FString& Name, const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy,
                    bool bShown);
    void HideOnly(const TArray<int32>& Keys, const FString& Name);
    void Remove(const TArray<int32>& Keys);

private:
    TArray<FRule> Rules;
    TMap<int32, TArray<int32>> RuleIndicesByKey;
    TOptional<uint32> Revision;
};

#endif
