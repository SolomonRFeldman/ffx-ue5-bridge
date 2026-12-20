#include "ActorReplacement/FFXBattleLookPublisher.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleLookPublisher)

bool UFFXBattleLookPublisher::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXBattleLookPublisher::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXActorHub* Hub = Collection.InitializeDependency<UFFXActorHub>();
    FrameStartHandle = Hub->OnFrameStart.AddUObject(this, &UFFXBattleLookPublisher::OnFrameStart);
}

void UFFXBattleLookPublisher::Deinitialize()
{
    if (UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>()) Hub->OnFrameStart.Remove(FrameStartHandle);
    Super::Deinitialize();
}

void UFFXBattleLookPublisher::OnFrameStart(bool bNewUpdate)
{
    if (!bNewUpdate) return;

    for (auto It = Applied.CreateIterator(); It; ++It)
    {
        if (!It->Key.IsValid()) It.RemoveCurrent();
    }

    const UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    for (AActor* StandIn : Hub->GetStandIns())
    {
        FFFXActorPlacementState Placement;
        if (Hub->TryGetPlacement(Hub->GetBoundActor(StandIn), Placement)) Apply(*StandIn, Placement.Look);
    }
}

void UFFXBattleLookPublisher::Apply(AActor& StandIn, const FFFXActorLook& Look)
{
    const FFFXActorLook* Previous = Applied.Find(&StandIn);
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
