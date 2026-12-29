#include "GameState/FFXActorStandIns.h"

#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"

void FFFXActorStandIns::Add(AActor& StandIn, UFFXActor& FfxActor, EFFXStandInRole Role)
{
    StandInsOf.FindOrAdd(&FfxActor).Add({ &StandIn, Role });
    ActorOf.Add(&StandIn, &FfxActor);
}

// Bot: Along with any that destroyed itself.
void FFFXActorStandIns::Remove(const AActor& StandIn)
{
    const auto IsGone = [&StandIn](const AActor* Linked) { return !Linked || Linked == &StandIn; };

    for (auto It = ActorOf.CreateIterator(); It; ++It)
    {
        if (IsGone(It->Key.ResolveObjectPtr())) It.RemoveCurrent();
    }
    for (auto It = StandInsOf.CreateIterator(); It; ++It)
    {
        It->Value.RemoveAll([&IsGone](const FLink& Link) { return IsGone(Link.StandIn.Get()); });
        if (It->Value.IsEmpty()) It.RemoveCurrent();
    }
}

TArray<AActor*> FFFXActorStandIns::GetAll() const
{
    TArray<AActor*> All;
    for (const TPair<TObjectKey<const UFFXActor>, TArray<FLink>>& Of : StandInsOf)
    {
        for (const FLink& Link : Of.Value)
        {
            if (AActor* StandIn = Link.StandIn.Get()) All.Add(StandIn);
        }
    }
    return All;
}

TArray<AActor*> FFFXActorStandIns::StandingInFor(const UFFXActor& FfxActor, TOptional<EFFXStandInRole> Role) const
{
    TArray<AActor*> Found;
    const TArray<FLink>* Links = StandInsOf.Find(&FfxActor);
    if (!Links) return Found;

    for (const FLink& Link : *Links)
    {
        AActor* StandIn = Link.StandIn.Get();
        if (StandIn && (!Role || Link.Role == *Role)) Found.Add(StandIn);
    }
    return Found;
}

UFFXActor* FFFXActorStandIns::GetActorOf(const AActor* StandIn) const
{
    return ActorOf.FindRef(StandIn).Get();
}
