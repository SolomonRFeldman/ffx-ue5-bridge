#include "GameState/FFXBattleRecords.h"

#include "Effects/FFXBattleEffectKey.h"
#include "GameState/FFXTableReader.h"
#include "SceneCapture/FFXWorldTransform.h"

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

    TArray<FFFXHit> ToHits(const TArray<FFFXHitRecord>& Records, const UFFXTableReader& Tables)
    {
        TArray<FFFXHit> Hits;
        for (const FFFXHitRecord& Record : Records) Hits.Add(FFXBattleRecords::ToHit(Record, Tables));
        return Hits;
    }
}

TArray<FFFXCombatant> FFXBattleRecords::ToCombatants(const FFFXCombatantsRecord& Record)
{
    TArray<FFFXCombatant> Combatants;
    for (const FFFXCombatantRecord& Each : Record.Combatants)
    {
        FFFXCombatant& Combatant = Combatants.AddDefaulted_GetRef();
        Combatant.Number = Each.Chr;
        Combatant.Name = Each.Name;
        Combatant.bIsEnemy = Each.Chr >= FirstEnemy;
        Combatant.MonsterId = Combatant.bIsEnemy ? Each.ModelId : 0;
        Combatant.ActorSlot = Each.ActorSlot;
        Combatant.bDefeated = Each.bDead;
        Combatant.bOverkilled = Each.bOverkilled;
        Combatant.DefeatedBy = Each.KilledBy;
        Combatant.Hp = Each.Hp;
        Combatant.MaxHp = Each.MaxHp;
        Combatant.Mp = Each.Mp;
        Combatant.MaxMp = Each.MaxMp;
        Combatant.Overdrive = Each.Overdrive;
        Combatant.MaxOverdrive = Each.MaxOverdrive;
        Combatant.Strength = Each.Strength;
        Combatant.Defense = Each.Defense;
        Combatant.Magic = Each.Magic;
        Combatant.MagicDefense = Each.MagicDefense;
        Combatant.Agility = Each.Agility;
        Combatant.Luck = Each.Luck;
        Combatant.Evasion = Each.Evasion;
        Combatant.Accuracy = Each.Accuracy;
        Combatant.StrikeElements = Each.StrikeElements;
        Combatant.AbsorbedElements = Each.AbsorbedElements;
        Combatant.NullifiedElements = Each.NullifiedElements;
        Combatant.HalvedElements = Each.HalvedElements;
        Combatant.WeakToElements = Each.WeakToElements;
        Combatant.Statuses = Each.Statuses;
    }
    return Combatants;
}

TArray<FFFXCommand> FFXBattleRecords::ToCommands(const TArray<int32>& Ids, const UFFXTableReader& Tables)
{
    TArray<FFFXCommand> Commands;
    for (const int32 Id : Ids) Commands.Add(ToCommandOrItem(Id, Tables));
    return Commands;
}

FFFXHit FFXBattleRecords::ToHit(const FFFXHitRecord& Record, const UFFXTableReader& Tables)
{
    FFFXHit Hit;
    Hit.Target = Record.Target;
    Hit.Attacker = Record.Attacker;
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

FFFXBattleAction FFXBattleRecords::ToAction(const FFFXActionRecord& Record, const UFFXTableReader& Tables)
{
    FFFXBattleAction Action;
    Action.Attacker = Record.Attacker;
    Action.Command = ToCommandOrItem(Record.CommandId, Tables);
    Action.Targets = Record.Targets;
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

FFFXSpellCast FFXBattleRecords::ToSpell(const FFFXSpellCastRecord& Record, const UFFXTableReader& Tables)
{
    FFFXSpellCast Spell;
    Spell.MagicId = Record.MagicId;
    Spell.Phase = Record.Phase;
    Spell.Caster = Record.Caster;
    Spell.CastNumber = Record.Counter;
    Spell.Targets = Record.Targets;
    Spell.Hits = ToHits(Record.Hits, Tables);
    return Spell;
}

FFFXBattleEffect FFXBattleRecords::ToEffect(const FFFXBattleEffectRecord& Record, const UFFXTableReader& Tables)
{
    FFFXBattleEffect Effect;
    Effect.Instance = Record.Instance;
    Effect.SourceId = static_cast<uint16>(Record.Source);
    Effect.Source = FFXBattleEffectKey::DescribeSource(Effect.SourceId);
    Effect.Role = Record.Role;
    Effect.EffNo = Record.EffNo;
    Effect.DrawnOn = Record.DrawnOn;
    Effect.Copy = Record.Copy;
    Effect.CopyCount = Record.CopyCount;
    Effect.Attacker = Record.Attacker;
    Effect.Targets = Record.Targets;
    Effect.Hits = ToHits(Record.Hits, Tables);
    Effect.bHasTrail = Record.bHasTrail;
    if (Record.bHasTrail)
    {
        // Bot: FFX's 0x80 is 1.0.
        const auto Channel = [Colour = Record.TrailColour](int32 Byte) { return (Colour >> Byte * 8 & 0xFF) / 128.f; };
        Effect.TrailStart = FFXWorldTransform::PointMatrix().TransformPosition(Record.TrailStart);
        Effect.TrailEnd = FFXWorldTransform::PointMatrix().TransformPosition(Record.TrailEnd);
        Effect.TrailColour = FLinearColor(Channel(0), Channel(1), Channel(2), Channel(3));
    }
    return Effect;
}
