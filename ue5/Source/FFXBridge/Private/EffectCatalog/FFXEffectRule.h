#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "CharacterSource/FFXReplacedByMenu.h"
#include "Replacement/FFXEffectRules.h"
#include "Replacement/FFXReplacementSubsystem.h"

namespace FFXEffectRule
{
    // Bot: What the rules at one row do, e.g. "BP_BladeTrail", "BP_BladeTrail + BP_Sparks". Rules is not empty.
    FString Describe(const TArray<FFFXEffectRule>& Rules);

    // Bot: What the rules at a row of Total keys do, each with how many of them it holds, Listed being how many any
    // holds: as Describe when each holds them all, else e.g. "BP_Save at 40 entries · FFX's at 5 entries". One and Many
    // name a key. RulesHeld is not empty.
    FString DescribeAcross(const TArray<TPair<FFFXEffectRule, int32>>& RulesHeld, int32 Listed, int32 Total, const TCHAR* One, const TCHAR* Many);

    // Bot: DescribeAcross for the rules listing any of Keys.
    template <typename KeyType>
    FString DescribeAt(const TFFXEffectRules<KeyType>& Rules, TConstArrayView<KeyType> Keys, const TCHAR* One, const TCHAR* Many)
    {
        int32 Listed = 0;
        for (const KeyType& Key : Keys) Listed += Rules.At(Key).IsEmpty() ? 0 : 1;

        TArray<TPair<FFFXEffectRule, int32>> RulesHeld;
        for (const FFFXEffectRule* Rule : Rules.Listing(Keys))
        {
            int32 Held = 0;
            for (const KeyType& Key : Keys) Held += Rules.Lists(*Rule, Key) ? 1 : 0;
            RulesHeld.Emplace(*Rule, Held);
        }
        return DescribeAcross(RulesHeld, Listed, Keys.Num(), One, Many);
    }
}

// Bot: The rules one FFX Effects row reads and writes: a battle effect rule key, a spell's magic id or a field effect's
// entries. As an actor's Replaced By, a row's stand-ins add up, each spawning its own; dropping the last brings FFX's
// effect back.
class IFFXStandInTarget
{
public:
    virtual ~IFFXStandInTarget() = default;

    // Bot: Every rule of the row itself.
    virtual TArray<FFFXEffectRule> OwnRules() const = 0;

    // Bot: What the row's own rules do. Only called when it has some.
    virtual FString Describe() const { return FFXEffectRule::Describe(OwnRules()); }

    // Bot: What other roots' stand-ins play at the row (FFXReplacedByMenu::InGameNote); empty when none do.
    virtual FString InGame() const { return FString(); }

    // Bot: What decides the row with no rule of its own.
    virtual FText InheritedLabel() const { return INVTEXT("FFX's effect"); }

    // Bot: Adds Class's stand-in to the row, or drops it when bStandsIn is false.
    virtual void SetStandIn(const TSoftClassPtr<AActor>& Class, bool bStandsIn) = 0;
};

// Bot: A row whose rules are its family's authoring rules listing any of its Keys, beside the merged rules that play
// there. One and Many name a key in Describe.
template <typename KeyType>
class TFFXKeyedStandInTarget : public IFFXStandInTarget
{
public:
    TFFXKeyedStandInTarget(TArray<KeyType> InKeys, const TCHAR* InOne, const TCHAR* InMany) : Keys(MoveTemp(InKeys)), One(InOne), Many(InMany) {}

    virtual TArray<FFFXEffectRule> OwnRules() const override
    {
        TArray<FFFXEffectRule> Own;
        for (const FFFXEffectRule* Rule : Rules().Listing(Keys)) Own.Add(*Rule);
        return Own;
    }

    virtual FString Describe() const override { return FFXEffectRule::DescribeAt(Rules(), TConstArrayView<KeyType>(Keys), One, Many); }

    virtual FString InGame() const override
    {
        TArray<TSoftClassPtr<AActor>> Playing;
        for (const FFFXEffectRule* Rule : PlayingRules().Listing(Keys)) Playing.AddUnique(Rule->StandIn);
        return FFXReplacedByMenu::InGameNote(Playing);
    }

protected:
    virtual const TFFXEffectRules<KeyType>& Rules() const = 0;
    virtual const TFFXEffectRules<KeyType>& PlayingRules() const = 0;

    TArray<KeyType> Keys;

private:
    const TCHAR* One;
    const TCHAR* Many;
};

#endif
