#include "GameState/FFXActorSubsystem.h"

#include "ActorReplacement/FFXModelPath.h"
#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Motion/FFXActorClip.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorAnimation.h"
#include "GameState/FFXActorPoint.h"
#include "GameState/FFXActorRoster.h"
#include "GameState/FFXActorStandIns.h"
#include "GameState/FFXSessionSubsystem.h"
#include "Realization/FFXRealizedActor.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorSubsystem)

namespace
{
    // Bot: Its place, and for one on an actor that actor's slot and the point's name.
    FString DescribePoint(const UFFXActorPoint& ActorPoint)
    {
        FString Text = ActorPoint.GetLocation().ToCompactString();
        if (EFFXModelPoint Point; ActorPoint.TryGetPoint(Point))
        {
            Text += FString::Printf(TEXT(" (%d %s)"), ActorPoint.GetActor()->GetSlot(), *StaticEnum<EFFXModelPoint>()->GetNameStringByValue(static_cast<int64>(Point)));
        }
        return Text;
    }
}

void UFFXActorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    StandIns = MakePimpl<FFFXActorStandIns>();
    Roster = MakePimpl<FFFXActorRoster>(*Collection.InitializeDependency<UFFXChannelSubsystem>(), *this);
}

void UFFXActorSubsystem::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
    Super::AddReferencedObjects(InThis, Collector);
    if (UFFXActorSubsystem* This = CastChecked<UFFXActorSubsystem>(InThis); This->Roster) This->Roster->AddReferencedObjects(Collector);
}

TArray<UFFXActor*> UFFXActorSubsystem::GetActors() const { return Roster->GetActors(); }
UFFXActor* UFFXActorSubsystem::GetActorInSlot(int32 Slot) const { return Roster->InSlot(Slot); }
uint32 UFFXActorSubsystem::GetTick() const { return Roster->GetTick(); }
uint32 UFFXActorSubsystem::GetFrameId() const { return static_cast<uint32>(Session->GetUpdateNumber()); }

TArray<UFFXActor*> UFFXActorSubsystem::GetActorsWithModel(const FString& Model) const
{
    uint16 ModelId = 0;
    if (!FFXModelPath::ToModelId(Model, ModelId))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: '%s' isn't an FFX model, e.g. chr/pc/c001"), *Model);
        return {};
    }
    return GetActors().FilterByPredicate([ModelId](const UFFXActor* Actor) { return Actor->GetModelId() == ModelId; });
}

bool UFFXActorSubsystem::IsModelReplaced(uint16 ModelId) const
{
    const UFFXReplacementSubsystem& Replacements = UFFXReplacementSubsystem::Get();
    if (ReplacementsRevision != Replacements.GetRevision())
    {
        ReplacementsRevision = Replacements.GetRevision();
        ReplacedModels.Reset();
        for (const FFFXActorStandIn& StandIn : Replacements.GetActorReplacements())
        {
            if (uint16 Replaced = 0; FFXModelPath::ToModelId(StandIn.Model, Replaced)) ReplacedModels.Add(Replaced);
        }
    }
    return ReplacedModels.Contains(ModelId);
}

TArray<AActor*> UFFXActorSubsystem::FindStandIns(const UFFXActor& Actor, TOptional<EFFXStandInRole> Role) const
{
    TArray<AActor*> Found = StandIns->StandingInFor(Actor, Role);
    // Bot: FFX draws a model itself until UE5's lit one is ready to show.
    Found.RemoveAll([](const AActor* StandIn) { const AFFXRealizedActor* Lit = Cast<AFFXRealizedActor>(StandIn); return Lit && !Lit->IsShown(); });
    return Found;
}
TArray<AActor*> UFFXActorSubsystem::GetAllStandIns() const { return StandIns->GetAll(); }
UFFXActor* UFFXActorSubsystem::GetActorOf(const AActor* StandIn) const { return StandIns->GetActorOf(StandIn); }

void UFFXActorSubsystem::AddStandIn(AActor& StandIn, UFFXActor& Actor, EFFXStandInRole Role)
{
    StandIns->Add(StandIn, Actor, Role);
}

void UFFXActorSubsystem::RemoveStandIn(const AActor& StandIn)
{
    StandIns->Remove(StandIn);
}

void UFFXActorSubsystem::RaiseEvents()
{
    // Bot: A game that starts is the session's to tell of, alone.
    const bool bSilent = ToldGamesStarted != Session->GetGamesStarted() || Session->IsGameStarting();
    ToldGamesStarted = Session->GetGamesStarted();

    TArray<UFFXActor*> Left;
    for (auto Told = ToldActors.CreateIterator(); Told; ++Told)
    {
        if (Told->Key->IsPresent()) continue;
        Left.Add(Told->Key);
        Told.RemoveCurrent();
    }
    if (!bSilent)
    {
        for (UFFXActor* Actor : Left) OnLeft.Broadcast(Actor);
    }

    for (UFFXActor* Actor : GetActors())
    {
        const bool bNew = !ToldActors.Contains(Actor);
        FFFXToldActor& Told = ToldActors.FindOrAdd(Actor);
        const bool bSwimChanged = Actor->IsSwimming() != Told.bSwimming;
        Told.bSwimming = Actor->IsSwimming();
        const bool bBabbleChanged = Actor->IsBabbling() != Told.bBabbling;
        Told.bBabbling = Actor->IsBabbling();
        if (bNew && !bSilent) OnAppeared.Broadcast(Actor);
        if (!bNew && !bSilent && bSwimChanged) (Told.bSwimming ? Actor->OnSwimStarted : Actor->OnSwimEnded).Broadcast(Actor);
        if (!bNew && !bSilent && bBabbleChanged) (Told.bBabbling ? Actor->OnBabbleStarted : Actor->OnBabbleEnded).Broadcast(Actor);
        RaiseAnimation(*Actor, Told.MotionVersion, bSilent);
    }
}

void UFFXActorSubsystem::RaiseAnimation(UFFXActor& Actor, uint32& ToldMotionVersion, bool bSilent)
{
    const FFFXActorClipRecord* Clip = Actor.FindClip();
    if (!Clip || Clip->Start.MotionVersion == ToldMotionVersion) return;

    ToldMotionVersion = Clip->Start.MotionVersion;
    if (!bSilent) Actor.OnAnimationStarted.Broadcast(&Actor);
}

FString UFFXActorSubsystem::Describe() const
{
    TArray<FString> Lines;
    for (const UFFXActor* Actor : GetActors())
    {
        FString Line = FString::Printf(TEXT("%d %s %s, head %s, %.0f cm/s"), Actor->GetSlot(), *Actor->GetModel(), *Actor->GetTransform().GetLocation().ToCompactString(),
                                       *Actor->GetModelPoint(EFFXModelPoint::Head).ToCompactString(), Actor->GetSpeed());
        if (const UFFXActorAnimation* Animation = Actor->GetAnimation())
        {
            Line += FString::Printf(TEXT(", %s %.0f/%d"), *Animation->GetMotion(), Animation->GetFrame(), Animation->GetFrameCount());
        }
        if (!Actor->IsVisible()) Line += TEXT(", not visible");
        if (Actor->IsReplaced()) Line += TEXT(", replaced");
        if (Actor->IsSwimming()) Line += TEXT(", swimming");
        if (Actor->IsBabbling()) Line += TEXT(", babbling");
        if (const UFFXActorPoint* LookTarget = Actor->GetLookTarget()) Line += TEXT(", looks at ") + DescribePoint(*LookTarget);
        if (const UFFXActorPoint* HoldPoint = Actor->GetHoldPoint()) Line += TEXT(", held at ") + DescribePoint(*HoldPoint);
        for (const UFFXActor* Held : Actor->GetHeldActors()) Line += FString::Printf(TEXT(", holds %d"), Held->GetSlot());
        for (const AActor* StandIn : Actor->GetStandIns()) Line += TEXT(", ") + StandIn->GetName();
        Lines.Add(Line);
    }
    return FString::Join(Lines, TEXT("\n"));
}
