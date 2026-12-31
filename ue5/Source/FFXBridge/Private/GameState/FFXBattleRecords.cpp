#include "GameState/FFXBattleRecords.h"

#include "GameState/FFXBattleObjects.h"
#include "GameState/FFXCombatant.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleRecords)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleTypes)

namespace
{
    constexpr int32 FirstEnemy = 20;

    // Bot: A command FFX's tables don't have keeps its id alone.
    FFFXCommand ToCommand(int32 Id, const UFFXTableReader& Tables)
    {
        if (const FFFXCommand* Found = Tables.Commands.Find(Id)) return *Found;

        FFFXCommand Unknown;
        Unknown.Id = Id;
        return Unknown;
    }

    // Bot: Battle uses items as commands, by the item's id.
    FFFXCommand ToCommandOrItem(int32 Id, const UFFXTableReader& Tables)
    {
        const FFFXItem* Item = Tables.Commands.Find(Id) ? nullptr : Tables.Items.Find(Id);
        FFFXCommand Command = ToCommand(Id, Tables);
        if (Item)
        {
            Command.Name = Item->Name;
            Command.Description = Item->Description;
            Command.Effect = Item->Effect;
        }
        return Command;
    }
}

bool FFXBattleRecords::IsEnemy(int32 Chr) { return Chr >= FirstEnemy; }

TArray<FFFXCommand> FFXBattleRecords::ToCommands(const TArray<int32>& Ids, const UFFXTableReader& Tables)
{
    TArray<FFFXCommand> Commands;
    for (const int32 Id : Ids) Commands.Add(ToCommandOrItem(Id, Tables));
    return Commands;
}

FFFXHit FFXBattleRecords::ToHit(const FFFXHitRecord& Record, const UFFXTableReader& Tables, const UFFXBattleObjects& Battle)
{
    FFFXHit Hit;
    Hit.Target = Battle.Find(Record.Target);
    Hit.Attacker = Battle.Find(Record.Attacker);
    Hit.Cause = Record.Cause;
    if (Record.Cause == EFFXHitCause::Command) Hit.Command = ToCommandOrItem(Record.CommandId, Tables);
    Hit.Outcome = Record.Outcome;
    Hit.Elements = Record.Elements;
    Hit.bCritical = Record.bCritical;
    Hit.bHalvedByProtect = Record.bHalvedByProtect;
    Hit.bHalvedByShell = Record.bHalvedByShell;
    Hit.bDamagesHp = Record.bDamagesHp;
    Hit.bDamagesMp = Record.bDamagesMp;
    Hit.bDamagesCtb = Record.bDamagesCtb;
    Hit.HpDamage = Record.HpDamage;
    Hit.MpDamage = Record.MpDamage;
    Hit.CtbDamage = Record.CtbDamage;
    return Hit;
}

FFFXBattleAction FFXBattleRecords::ToAction(const FFFXActionRecord& Record, const UFFXTableReader& Tables, const UFFXBattleObjects& Battle)
{
    FFFXBattleAction Action;
    Action.Attacker = Battle.Find(Record.Attacker);
    Action.Command = ToCommandOrItem(Record.CommandId, Tables);
    Action.Targets = Battle.FindAll(Record.Targets);
    return Action;
}

FFFXBattleRewards FFXBattleRecords::ToRewards(const FFFXRewardsRecord& Record, const UFFXTableReader& Tables)
{
    FFFXBattleRewards Rewards;
    Rewards.Gil = Record.Gil;
    Rewards.KeyItem = Record.KeyItem;
    for (const FFFXApRecord& Ap : Record.Ap) Rewards.Ap.Add(Ap.Chr, Ap.Ap);
    for (const FFFXItemRewardRecord& Each : Record.Items)
    {
        FFFXItemReward& Item = Rewards.Items.AddDefaulted_GetRef();
        Item.Item.Id = Each.Id;
        if (const FFFXItem* Found = Tables.Items.Find(Each.Id)) Item.Item = *Found;
        Item.Count = Each.Count;
    }
    for (const FFFXGearRewardRecord& Each : Record.Gear)
    {
        FFFXGearReward& Gear = Rewards.Gear.AddDefaulted_GetRef();
        Gear.Name = Each.Name;
        Gear.Owner = Each.Owner;
        Gear.bIsWeapon = Each.bIsWeapon;
        Gear.Slots = Each.Slots;
        for (const int32 Id : Each.Abilities)
        {
            FFFXGearAbility& Ability = Gear.Abilities.AddDefaulted_GetRef();
            Ability.Id = Id;
            if (const FFFXGearAbility* Found = Tables.GearAbilities.Find(Id)) Ability = *Found;
        }
    }
    return Rewards;
}
