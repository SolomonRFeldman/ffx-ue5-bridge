#include "Effects/FFXSpellSpawner.h"

#include "Effects/FFXEffectContextBuilder.h"
#include "Engine/World.h"
#include "GameState/FFXBattleRecords.h"
#include "GameState/FFXBattleSubsystem.h"
#include "GameState/FFXSpellCast.h"
#include "HAL/IConsoleManager.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSpellSpawner)

namespace
{
    TAutoConsoleVariable<bool> CVarLogSpells(
        TEXT("ffx.Spells.Log"), false,
        TEXT("Logs each hit FFX applies for a spell cast, with the caster, target and damage."));
}

bool UFFXSpellSpawner::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXSpellSpawner::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXSpellSpawner, STATGROUP_Tickables);
}

void UFFXSpellSpawner::Deinitialize()
{
    StandIns.DestroyAll();
    Super::Deinitialize();
}

void UFFXSpellSpawner::Tick(float DeltaTime)
{
    if (!GetWorld()->HasBegunPlay()) return;

    const UFFXBattleSubsystem& Battle = *GetWorld()->GetSubsystem<UFFXBattleSubsystem>();
    UFFXEffectRegistry& Registry = *GetWorld()->GetSubsystem<UFFXEffectRegistry>();
    TSet<FFFXCastKey> PresentCasts;
    TSet<FPlace> Present;
    for (const UFFXSpellCast* Spell : Battle.GetSpells())
    {
        const FFFXSpellCastRecord& Cast = Spell->GetRecord();
        const FFFXCastKey Key(Cast.Caster, Cast.Counter);
        PresentCasts.Add(Key);

        FFFXEffectState State{ FFXEffectContextBuilder::Spell(Cast, Battle) };
        State.Hits = Hits.Follow(Key, Cast.Hits, [&](const FFFXHitRecord& Hit)
        {
            const FFFXEffectHit Seen = FFXEffectContextBuilder::Hit(Hit, Battle);
            UE_CLOG(CVarLogSpells.GetValueOnGameThread(), LogTemp, Log, TEXT("[spells] spell %d by chr %d (cast %d, phase %d) hit %s"),
                    Cast.MagicId, Cast.Caster, Cast.Counter, static_cast<int32>(Cast.Phase), *FFXEffectContextBuilder::DescribeHit(Seen));
            return Seen;
        });
        const TArray<FFFXEffectCharacter> Targets = State.Context.Targets;
        const FFFXEffectHandle Effect = Live.Publish(Registry, EFFXEffectFamily::Spell, Key, MoveTemp(State));
        for (const FFFXEffectCharacter& Target : Targets) Follow(Cast, Effect, Target, Present);
    }
    StandIns.RetireAllBut(Present);
    Live.EndAllBut(Registry, PresentCasts);
    Hits.KeepOnly(PresentCasts);
}

void UFFXSpellSpawner::Follow(const FFFXSpellCastRecord& Cast, const FFFXEffectHandle& Effect, const FFFXEffectCharacter& Target, TSet<FPlace>& Present)
{
    const FPlace Place(FFFXCastKey(Cast.Caster, Cast.Counter), Target.Chr);
    Present.Add(Place);

    TArray<FFFXWantedStandIn, TInlineAllocator<2>> Wanted;
    if (Target.bHasModel)
    {
        for (const FFFXEffectRule& Rule : UFFXReplacementSubsystem::Get().GetSpellRules().At(Cast.MagicId))
        {
            if (Rule.SpawnsAnything()) Wanted.Add({ &Rule, Target.Chr });
        }
    }
    StandIns.Keep(*GetWorld(), Place, Wanted, Effect);
}
