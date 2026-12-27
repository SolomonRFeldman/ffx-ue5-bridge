#include "Replacement/FFXSuppressionSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Engine/World.h"
#include "Replacement/FFXReplacementSubsystem.h"

bool UFFXSuppressionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXSuppressionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UFFXChannelSubsystem>();

    UFFXReplacementSubsystem::Get().OnSuppressionChanged.AddUObject(this, &UFFXSuppressionSubsystem::Send);
    Send();
}

void UFFXSuppressionSubsystem::Deinitialize()
{
    UFFXReplacementSubsystem::Get().OnSuppressionChanged.RemoveAll(this);
    Super::Deinitialize();
}

void UFFXSuppressionSubsystem::Send()
{
    GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->SetState(TEXT("ffx.suppression"), UFFXReplacementSubsystem::Get().GetSuppression());
}
