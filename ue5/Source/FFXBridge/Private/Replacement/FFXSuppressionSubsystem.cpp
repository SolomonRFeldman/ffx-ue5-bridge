#include "Replacement/FFXSuppressionSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Replacement/FFXReplacementSubsystem.h"

bool UFFXSuppressionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXSuppressionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Sender = Collection.InitializeDependency<UFFXChannelSubsystem>()->SendState<FFFXSuppression>(TEXT("ffx.suppression"));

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
    Sender.Set(UFFXReplacementSubsystem::Get().GetSuppression());
}
