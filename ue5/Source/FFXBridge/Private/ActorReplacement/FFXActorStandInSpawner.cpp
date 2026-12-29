#include "ActorReplacement/FFXActorStandInSpawner.h"

#include "ActorReplacement/FFXModelPath.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXLevelSubsystem.h"
#include "Realization/FFXRealizedActor.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Replacement/FFXStandInRetirement.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorStandInSpawner)

bool UFFXActorStandInSpawner::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXActorStandInSpawner::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Actors = Collection.InitializeDependency<UFFXActorSubsystem>();
    FfxLevel = Collection.InitializeDependency<UFFXLevelSubsystem>();
    PreActorTickHandle = FWorldDelegates::OnWorldPreActorTick.AddUObject(this, &UFFXActorStandInSpawner::OnWorldPreActorTick);
}

// Bot: For the next game played, as FFX keeps what it was last told. Not in Deinitialize, when the listeners' channels may be gone.
void UFFXActorStandInSpawner::OnWorldEndPlay(UWorld& InWorld)
{
    UFFXReplacementSubsystem::Get().SetShownRealizedModels({});
    Super::OnWorldEndPlay(InWorld);
}

void UFFXActorStandInSpawner::Deinitialize()
{
    FWorldDelegates::OnWorldPreActorTick.Remove(PreActorTickHandle);
    Super::Deinitialize();
}

void UFFXActorStandInSpawner::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
    Super::AddReferencedObjects(InThis, Collector);
    for (TPair<TObjectPtr<UFFXActor>, FSpawned>& Spawned : CastChecked<UFFXActorStandInSpawner>(InThis)->SpawnedOn) Collector.AddReferencedObject(Spawned.Key);
}

void UFFXActorStandInSpawner::OnWorldPreActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld() || !World->HasBegunPlay() || !Bridge.IsFrameFresh(World)) return;

    RetireOutdated(FollowStandIns());
    SpawnMissing();
    PublishShownRealizedModels();
    OnStandInsReady.Broadcast();
}

bool UFFXActorStandInSpawner::FollowStandIns()
{
    const bool bNewLevel = FfxLevel->GetLevelName() != Level;
    Level = FfxLevel->GetLevelName();

    const UFFXReplacementSubsystem& Replacements = UFFXReplacementSubsystem::Get();
    if (Replacements.GetRevision() == IndexedRevision) return bNewLevel;

    IndexedRevision = Replacements.GetRevision();
    StandInsByModel.Reset();
    IndexStandIns(Replacements.GetActorReplacements(), EFFXStandInRole::Replaces);
    IndexStandIns(Replacements.GetActorAdditions(), EFFXStandInRole::Adds);
    return true;
}

void UFFXActorStandInSpawner::IndexStandIns(const TArray<FFFXActorStandIn>& StandIns, EFFXStandInRole Role)
{
    for (const FFFXActorStandIn& StandIn : StandIns)
    {
        uint16 ModelId = 0;
        if (!FFXModelPath::ToModelId(StandIn.Model, ModelId))
        {
            UE_LOG(LogTemp, Error, TEXT("[actor-stand-ins] '%s' isn't an FFX model, e.g. chr/pc/c001"), *StandIn.Model);
            continue;
        }

        TArray<FModelStandIn>& Classes = StandInsByModel.FindOrAdd(ModelId);
        if (!StandIn.ReplacedBy.IsNull()) Classes.Add({ StandIn.ReplacedBy, Role });
    }
}

TArray<UFFXActorStandInSpawner::FModelStandIn> UFFXActorStandInSpawner::StandInsOf(uint16 ModelId) const
{
    TArray<FModelStandIn> StandIns = StandInsByModel.FindRef(ModelId);
    FString Model;
    if (FFXModelPath::ToPath(ModelId, Model) && UFFXReplacementSubsystem::Get().IsRealizedInRoom(Level, Model))
    {
        StandIns.Add({ AFFXRealizedActor::StaticClass(), EFFXStandInRole::Replaces });
    }
    return StandIns;
}

void UFFXActorStandInSpawner::RetireOutdated(bool bStandInsChanged)
{
    for (auto Spawned = SpawnedOn.CreateIterator(); Spawned; ++Spawned)
    {
        const UFFXActor& FfxActor = *Spawned->Key;
        if (FfxActor.IsPresent() && (!bStandInsChanged || Spawned->Value.StandIns == StandInsOf(FfxActor.GetModelId()))) continue;

        Retire(Spawned->Value);
        Spawned.RemoveCurrent();
    }
}

void UFFXActorStandInSpawner::Retire(const FSpawned& Spawned)
{
    for (const TWeakObjectPtr<AActor>& StandIn : Spawned.Actors)
    {
        AActor* Actor = StandIn.Get();
        if (!Actor) continue;
        FFXStandInRetirement::Retire(*Actor);
        Actors->RemoveStandIn(*Actor);
    }
}

void UFFXActorStandInSpawner::SpawnMissing()
{
    for (UFFXActor* FfxActor : Actors->GetActors())
    {
        if (!SpawnedOn.Contains(FfxActor)) SpawnedOn.Add(FfxActor, SpawnOn(*FfxActor));
    }
}

UFFXActorStandInSpawner::FSpawned UFFXActorStandInSpawner::SpawnOn(UFFXActor& FfxActor)
{
    FSpawned Spawned;
    Spawned.StandIns = StandInsOf(FfxActor.GetModelId());
    const FTransform Initial = FfxActor.GetTransform();

    for (const FModelStandIn& StandIn : Spawned.StandIns)
    {
        UClass* ActorClass = StandIn.Class.LoadSynchronous();
        if (!ActorClass)
        {
            UE_LOG(LogTemp, Error, TEXT("[actor-stand-ins] %s's stand-in %s doesn't load"), *FfxActor.GetModel(), *StandIn.Class.ToString());
            continue;
        }
        UFFXReplacementSubsystem::Get().CheckLoadedStandIn(*ActorClass);

        AActor* Actor = GetWorld()->SpawnActorDeferred<AActor>(ActorClass, Initial, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        Spawned.Actors.Add(Actor);
        Actors->AddStandIn(*Actor, FfxActor, StandIn.Role);
        Actor->FinishSpawning(Initial);
    }
    return Spawned;
}

void UFFXActorStandInSpawner::PublishShownRealizedModels() const
{
    TSet<FString> Shown;
    for (const TPair<TObjectPtr<UFFXActor>, FSpawned>& Spawned : SpawnedOn)
    {
        for (const TWeakObjectPtr<AActor>& Actor : Spawned.Value.Actors)
        {
            const AFFXRealizedActor* Realized = Cast<AFFXRealizedActor>(Actor.Get());
            FString Model;
            if (Realized && Realized->IsShown() && FFXModelPath::ToPath(Spawned.Key->GetModelId(), Model)) Shown.Add(Model);
        }
    }
    UFFXReplacementSubsystem::Get().SetShownRealizedModels(Shown);
}
