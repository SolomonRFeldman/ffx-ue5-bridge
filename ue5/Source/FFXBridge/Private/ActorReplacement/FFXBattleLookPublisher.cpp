#include "ActorReplacement/FFXBattleLookPublisher.h"

#include "ActorReplacement/FFXActorStandInSpawner.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleLookPublisher)

bool UFFXBattleLookPublisher::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXBattleLookPublisher::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXActorStandInSpawner* Spawner = Collection.InitializeDependency<UFFXActorStandInSpawner>();
    StandInsReadyHandle = Spawner->OnStandInsReady.AddUObject(this, &UFFXBattleLookPublisher::Publish);
}

void UFFXBattleLookPublisher::Deinitialize()
{
    if (UFFXActorStandInSpawner* Spawner = GetWorld()->GetSubsystem<UFFXActorStandInSpawner>()) Spawner->OnStandInsReady.Remove(StandInsReadyHandle);
    Super::Deinitialize();
}

void UFFXBattleLookPublisher::Publish()
{
    for (auto It = Applied.CreateIterator(); It; ++It)
    {
        if (!It->Key.IsValid()) It.RemoveCurrent();
    }

    const UFFXActorSubsystem& Actors = *GetWorld()->GetSubsystem<UFFXActorSubsystem>();
    for (AActor* StandIn : Actors.GetAllStandIns()) Apply(*StandIn, Actors.GetActorOf(StandIn)->GetLookRecord());
}

void UFFXBattleLookPublisher::Apply(AActor& StandIn, const FFFXActorLookRecord& Look)
{
    const FFFXActorLookRecord* Previous = Applied.Find(&StandIn);
    if (Previous && *Previous == Look) return;

    Applied.Add(&StandIn, Look);
    const FVector4 VertexColourHeight(Look.VertexColourHeightNow, Look.VertexColourHeightGradient, 0.0, 0.0);

    TArray<UPrimitiveComponent*> Primitives;
    StandIn.GetComponents(Primitives);
    for (UPrimitiveComponent* Primitive : Primitives)
    {
        Primitive->SetCustomPrimitiveDataVector4(ColourIndex, FVector4(Look.Colour));
        Primitive->SetCustomPrimitiveDataVector4(HsvScaleIndex, FVector4(Look.HsvScale));
        Primitive->SetCustomPrimitiveDataVector4(VertexColourOriginIndex, FVector4(Look.VertexColourOrigin));
        Primitive->SetCustomPrimitiveDataVector4(VertexColourModifyIndex, FVector4(Look.VertexColourModify));
        Primitive->SetCustomPrimitiveDataVector4(VertexColourHeightIndex, VertexColourHeight);
    }
}
